/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body - 人体活动识别
  * @description    : 使用MPU6050传感器和AI模型识别人体活动
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "mpu6050.h"
#include "tflm_inference.h"
#include "i2c_diagnosis.h"
#include "led_display.h"
#include "ssd1306.h"
#include "fl_client.h"
#include "fl_uart_rx.h"
#include <stdio.h>
#include <string.h>

/* Private variables ---------------------------------------------------------*/
extern I2C_HandleTypeDef hi2c1;
extern TIM_HandleTypeDef htim2;
extern UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */
static volatile uint8_t sample_flag = 0;    // 采样标志
static uint32_t sample_count = 0;           // 采样计数
static TFLM_Result last_result;             // 最后的识别结果
static float sensor_buffer[TFLM_INPUT_SIZE]; // 传感器数据缓冲区 (90*3 = 270)
static uint32_t last_oled_update = 0;
static FL_Client g_fl_client;
/* 当 PC Server 连接后关闭 printf 文本输出，避免与二进制协议抢占 UART */
volatile uint8_t g_text_log_enabled = 1;
/* FL 模式标志：连接后更优先处理串口命令，避免 delay 造成超时 */
volatile uint8_t g_fl_mode = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);

/* USER CODE BEGIN PFP */
void PrintWelcomeMessage(void);
void PrintResult(TFLM_Result *result);
int _write(int file, char *ptr, int len);
static void FL_YieldMs(uint32_t ms);
/* USER CODE END PFP */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();

  /* USER CODE BEGIN 2 */
  printf("\r\n\r\n");
  printf("========================================\r\n");
  printf("  STM32 Human Activity Recognition\r\n");
  printf("========================================\r\n\r\n");

  /* 初始化OLED */
  printf("Initializing OLED...\r\n");
  if (SSD1306_Init(&hi2c1)) {
      printf("OLED initialized!\r\n");
      SSD1306_Clear();
      SSD1306_SetCursor(20, 25);
      SSD1306_WriteString("System Ready!", FONT_6x8, WHITE);
      SSD1306_UpdateScreen();
      HAL_Delay(1000);
  }
  HAL_Delay(100);
  
  /* 初始化MPU6050 */
  printf("Initializing MPU6050...\r\n");
  
  /* 先执行 I2C 总线复位，清除可能的死锁状态 */
  I2C_BusReset(&hi2c1);
  
  /* 降低 I2C 速度以提高稳定性 */
  printf("Lowering I2C speed for better stability...\r\n");
  I2C_ForceReinit(&hi2c1);
  
  /* 运行详细的 I2C 诊断 */
  I2C_DetailedDiagnosis(&hi2c1);
  
  /* 如果找到了 MPU6050，进行写入测试 */
  printf("Testing I2C write capability...\r\n");
  I2C_TestWrite(&hi2c1, MPU6050_ADDR);
  
  /* 尝试初始化 MPU6050 */
  if (MPU6050_Init(&hi2c1) != HAL_OK) {
    printf("ERROR: MPU6050 initialization failed!\r\n");
    printf("Possible reasons:\r\n");
    printf("  1. Check I2C connections (SCL→PB6, SDA→PB7)\r\n");
    printf("  2. MPU6050 VCC must be 3.3V (not 5V!)\r\n");
    printf("  3. AD0 pin must connect to GND\r\n");
    printf("  4. Check if sensor is powered\r\n");
    printf("\r\nTrying with simulated data instead...\r\n\r\n");
    
    /* 不调用 Error_Handler()，继续使用模拟数据 */
    goto use_simulated_data;
  }
  
  printf("MPU6050 initialized successfully!\r\n\r\n");
  
  use_simulated_data:
  
  /* 初始化AI模型 */
  printf("Initializing AI model...\r\n");
  if (TFLM_Init() != 0) {
    printf("ERROR: AI model initialization failed!\r\n");
    Error_Handler();
  }
  printf("AI model initialized successfully!\r\n\r\n");

  /* 初始化联邦学习客户端（通过 UART1 与 PC Server 通信） */
  printf("Initializing Federated Learning client (UART)...\r\n");
  /* 启用 UART RX 中断环形缓冲，避免主循环 delay 导致丢帧 */
  FL_UartRx_Init(&huart1);
  FL_Client_Init(&g_fl_client, &huart1);
  printf("FL client initialized. Send HELLO from PC to start.\r\n\r\n");
  
  /* 初始化 LED 显示 */
  printf("Initializing LED display...\r\n");
  LED_Display_Init();
  printf("LED display initialized!\r\n\r\n");
  
  /* 启动定时器（50ms采样周期，20Hz采样率）*/
  printf("Starting data collection (20Hz)...\r\n");
  printf("Window size: %d samples (%.1f seconds)\r\n\r\n", 
         TFLM_INPUT_SIZE / 3, (float)(TFLM_INPUT_SIZE / 3) / 20.0f);
  HAL_TIM_Base_Start_IT(&htim2);
  
  printf("System ready! Start moving...\r\n");
  printf("========================================\r\n\r\n");
  
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* 处理来自 PC Server 的 FL 命令（非阻塞轮询） */
    FL_Client_Poll(&g_fl_client);

    /* 检查是否需要采样 */
    if (sample_flag) {
      sample_flag = 0;
      
      /* 给 I2C 总线一点恢复时间 */
      if (g_fl_mode) FL_YieldMs(5);
      else HAL_Delay(5);
      
      /* 使用真实的 MPU6050/MPU6000 数据 */
      MPU6050_Data mpu_data;
      if (MPU6050_ReadAll(&hi2c1, &mpu_data) == HAL_OK) {
        if (sample_count < (TFLM_INPUT_SIZE / 3)) {
          sensor_buffer[sample_count * 3 + 0] = mpu_data.accel_x;
          sensor_buffer[sample_count * 3 + 1] = mpu_data.accel_y;
          sensor_buffer[sample_count * 3 + 2] = mpu_data.accel_z;
          
          sample_count++;
          
          /* 每10个样本打印一次进度和实时数据 */
          if (sample_count % 10 == 0) {
            printf("Collecting data... %lu/%d samples\r\n", 
                   sample_count, TFLM_INPUT_SIZE / 3);
            printf("  Accel: X=%.2fg Y=%.2fg Z=%.2fg\r\n", 
                   mpu_data.accel_x, mpu_data.accel_y, mpu_data.accel_z);
            printf("  Gyro:  X=%.1f°/s Y=%.1f°/s Z=%.1f°/s\r\n", 
                   mpu_data.gyro_x, mpu_data.gyro_y, mpu_data.gyro_z);
          }
          
          /* 数据收集完成，运行推理 */
          if (sample_count >= (TFLM_INPUT_SIZE / 3)) {
            printf("\r\nRunning AI inference...\r\n");
            
            if (TFLM_RunInference(sensor_buffer, &last_result) == 0) {
              /* 打印识别结果 */
              PrintResult(&last_result);
              
              /* 更新 LED 显示 */
              LED_Display_Update(&last_result);
              
              /* 添加 OLED 显示 (降低更新频率，避免 I2C 总线过载) */
              if (HAL_GetTick() - last_oled_update > 1000) {  // 降低到 1000ms
                /* 在 OLED 更新前，给 I2C 总线一点准备时间 */
                if (g_fl_mode) FL_YieldMs(20);
                else HAL_Delay(20);
                
                SSD1306_DisplayActivity(
                  TFLM_GetActivityName(last_result.activity),
                  last_result.confidence,
                  last_result.probabilities
                );
                last_oled_update = HAL_GetTick();
                
                /* OLED 更新后，给 I2C 总线足够的恢复时间 */
                if (g_fl_mode) FL_YieldMs(100);
                else HAL_Delay(100);  // 增加到 100ms
              }

              /* 如果 PC 预先下发了 label，则对“本次窗口”执行输出层本地训练并上报 DP 梯度 */
              FL_Client_OnWindowDone(&g_fl_client);
            } else {
              printf("ERROR: Inference failed!\r\n\r\n");
            }
            
            /* 重置计数器 */
            sample_count = 0;
            printf("Ready for next detection...\r\n");
            printf("----------------------------------------\r\n\r\n");
          }
        }
      } else {
        /* MPU6050 读取失败 - 可能是 I2C 总线卡住了 */
        static uint32_t error_count = 0;
        error_count++;
        
        /* 不要每次都打印，避免刷屏 */
        if (error_count % 10 == 1) {
          printf("WARNING: Failed to read MPU6050 data (error count: %lu)\r\n", error_count);
        }
        
        /* 如果连续失败超过 5 次，尝试重置 I2C 总线 */
        if (error_count >= 5 && error_count % 5 == 0) {
          printf("\r\n========================================\r\n");
          printf("  I2C BUS RECOVERY\r\n");
          printf("========================================\r\n");
          printf("Attempting to recover I2C bus...\r\n");
          
          /* 步骤 1: 强制重新初始化 I2C */
          HAL_I2C_DeInit(&hi2c1);
          HAL_Delay(50);
          MX_I2C1_Init();
          HAL_Delay(50);
          
          /* 步骤 2: 重新初始化 MPU6050 */
          printf("Re-initializing MPU6050...\r\n");
          if (MPU6050_Init(&hi2c1) == HAL_OK) {
            printf("  ✓ MPU6050 re-initialized\r\n");
            
            /* 步骤 3: 重新初始化 OLED */
            printf("Re-initializing OLED...\r\n");
            HAL_Delay(100);
            
            if (SSD1306_Init(&hi2c1)) {
              printf("  ✓ OLED re-initialized\r\n");
              
              /* 显示恢复成功信息 */
              SSD1306_Clear();
              SSD1306_SetCursor(10, 20);
              SSD1306_WriteString("I2C Recovered", FONT_6x8, WHITE);
              SSD1306_SetCursor(20, 35);
              SSD1306_WriteString("System Ready", FONT_6x8, WHITE);
              SSD1306_UpdateScreen();
              HAL_Delay(50);
            } else {
              printf("  ✗ OLED re-initialization failed\r\n");
            }
            
            printf("========================================\r\n");
            printf("I2C bus recovered successfully!\r\n");
            printf("========================================\r\n\r\n");
            error_count = 0;
          } else {
            printf("  ✗ MPU6050 re-initialization failed\r\n");
            printf("========================================\r\n");
            printf("I2C recovery failed!\r\n");
            printf("========================================\r\n\r\n");
          }
        }
      }
    }
    
    /* LED 显示任务（在主循环中持续运行） */
    LED_Display_Task();
    
    /* USER CODE END WHILE */
  }
  /* USER CODE END 3 */
}

/**
  * @brief 定时器中断回调函数（每50ms触发一次）
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2) {
    sample_flag = 1;  // 设置采样标志
  }
}

/**
  * @brief 打印识别结果
  */
void PrintResult(TFLM_Result *result)
{
  printf("\r\n========================================\r\n");
  printf("  DETECTION RESULT\r\n");
  printf("========================================\r\n");
  printf("Activity: %s\r\n", TFLM_GetActivityName(result->activity));
  printf("Confidence: %.2f%%\r\n", result->confidence);
  printf("Inference Time: %lu ms\r\n", result->inference_time_ms);
  printf("\r\nProbabilities:\r\n");
  printf("  Walking:    %.2f%%\r\n", result->probabilities[0] * 100.0f);
  printf("  Jogging:    %.2f%%\r\n", result->probabilities[1] * 100.0f);
  printf("  Upstairs:   %.2f%%\r\n", result->probabilities[2] * 100.0f);
  printf("  Downstairs: %.2f%%\r\n", result->probabilities[3] * 100.0f);
  printf("  Standing:   %.2f%%\r\n", result->probabilities[4] * 100.0f);
  printf("  Sitting:    %.2f%%\r\n", result->probabilities[5] * 100.0f);
  printf("========================================\r\n\r\n");
}

/**
  * @brief System Clock Configuration
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  */
static void MX_I2C1_Init(void)
{
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function (50ms period for 20Hz sampling)
  */
static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 7199;  // 72MHz / 7200 = 10kHz
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 499;      // 10kHz / 500 = 20Hz (50ms period)
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART1 Initialization Function
  */
static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);

  /*Configure GPIO pin : PC13 (LED) */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
}

/**
  * @brief  Retargets the C library printf function to the USART.
  */
int _write(int file, char *ptr, int len)
{
  (void)file;
  if (!g_text_log_enabled) {
    return len; /* silent mode */
  }
  HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, HAL_MAX_DELAY);
  return len;
}

static void FL_YieldMs(uint32_t ms)
{
  for (uint32_t i = 0; i < ms; i++) {
    /* Keep FL protocol responsive during waits */
    FL_Client_Poll(&g_fl_client);
    HAL_Delay(1);
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
    /* Toggle LED to indicate error */
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    HAL_Delay(200);
  }
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
}
#endif /* USE_FULL_ASSERT */

