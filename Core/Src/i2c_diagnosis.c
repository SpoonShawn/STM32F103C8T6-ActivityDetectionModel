/* I2C 诊断和测试代码 */

#include "main.h"
#include "i2c.h"
#include <stdio.h>

/**
 * @brief 强制重新初始化 I2C
 */
HAL_StatusTypeDef I2C_ForceReinit(I2C_HandleTypeDef *hi2c)
{
    printf("Force re-initializing I2C...\r\n");
    
    /* 1. 反初始化 */
    if (HAL_I2C_DeInit(hi2c) != HAL_OK) {
        printf("ERROR: Failed to de-init I2C\r\n");
        return HAL_ERROR;
    }
    
    HAL_Delay(100);
    
    /* 2. 重新初始化（降低速度到 10kHz 进行测试） */
    hi2c->Instance = I2C1;
    hi2c->Init.ClockSpeed = 10000;  // 极低速 10kHz 用于诊断
    hi2c->Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c->Init.OwnAddress1 = 0;
    hi2c->Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c->Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c->Init.OwnAddress2 = 0;
    hi2c->Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c->Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    
    if (HAL_I2C_Init(hi2c) != HAL_OK) {
        printf("ERROR: Failed to re-init I2C\r\n");
        return HAL_ERROR;
    }
    
    printf("✓ I2C re-initialized successfully at 10kHz (diagnostic mode)\r\n");
    return HAL_OK;
}

/**
 * @brief I2C 总线复位（软件方法）
 */
HAL_StatusTypeDef I2C_BusReset(I2C_HandleTypeDef *hi2c)
{
    printf("\r\nPerforming I2C bus reset...\r\n");
    
    /* 方法 1: 软件复位 */
    __HAL_I2C_DISABLE(hi2c);
    HAL_Delay(10);
    __HAL_I2C_ENABLE(hi2c);
    HAL_Delay(10);
    
    /* 方法 2: 通过 GPIO 模拟时钟脉冲来解除总线锁定 */
    printf("Generating clock pulses to unlock bus...\r\n");
    
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    /* 临时配置为 GPIO 输出 */
    GPIO_InitStruct.Pin = GPIO_PIN_6 | GPIO_PIN_7;  // PB6=SCL, PB7=SDA
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    
    /* 生成 9 个时钟脉冲 */
    for (int i = 0; i < 9; i++) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
        HAL_Delay(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
        HAL_Delay(1);
    }
    
    /* 生成 STOP 条件 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    HAL_Delay(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
    HAL_Delay(1);
    
    /* 恢复为 I2C 模式 */
    GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
    
    /* 重新初始化 I2C */
    HAL_I2C_DeInit(hi2c);
    HAL_Delay(10);
    I2C_ForceReinit(hi2c);
    
    printf("✓ I2C bus reset complete\r\n\r\n");
    return HAL_OK;
}

/**
 * @brief 详细的 I2C 诊断函数
 */
void I2C_DetailedDiagnosis(I2C_HandleTypeDef *hi2c)
{
    printf("\r\n=== I2C Detailed Diagnosis ===\r\n");
    
    /* 1. 检查 I2C 句柄 */
    if (hi2c == NULL) {
        printf("ERROR: I2C handle is NULL!\r\n");
        return;
    }
    printf("✓ I2C handle is valid\r\n");
    
    /* 2. 检查 I2C 实例 */
    if (hi2c->Instance == I2C1) {
        printf("✓ I2C Instance: I2C1\r\n");
    } else if (hi2c->Instance == I2C2) {
        printf("✓ I2C Instance: I2C2\r\n");
    } else {
        printf("ERROR: Unknown I2C instance!\r\n");
        return;
    }
    
    /* 3. 检查 I2C 状态 */
    HAL_I2C_StateTypeDef state = HAL_I2C_GetState(hi2c);
    printf("I2C State: ");
    switch (state) {
        case HAL_I2C_STATE_RESET:
            printf("RESET (not initialized)\r\n");
            break;
        case HAL_I2C_STATE_READY:
            printf("READY ✓\r\n");
            break;
        case HAL_I2C_STATE_BUSY:
            printf("BUSY\r\n");
            break;
        case HAL_I2C_STATE_ERROR:
            printf("ERROR!\r\n");
            break;
        default:
            printf("Unknown (%d)\r\n", state);
    }
    
    /* 4. 检查时钟使能 */
    #ifdef __HAL_RCC_I2C1_IS_CLK_ENABLED
    if (__HAL_RCC_I2C1_IS_CLK_ENABLED()) {
        printf("✓ I2C1 clock is enabled\r\n");
    } else {
        printf("ERROR: I2C1 clock is NOT enabled!\r\n");
        printf("Fix: Enable I2C1 clock in CubeMX\r\n");
    }
    #endif
    
    /* 5. 检查 GPIO 时钟 */
    #ifdef __HAL_RCC_GPIOB_IS_CLK_ENABLED
    if (__HAL_RCC_GPIOB_IS_CLK_ENABLED()) {
        printf("✓ GPIOB clock is enabled\r\n");
    } else {
        printf("ERROR: GPIOB clock is NOT enabled!\r\n");
    }
    #endif
    
    /* 6. 检查 I2C 配置 */
    printf("\nI2C Configuration:\r\n");
    printf("  Clock Speed: %lu Hz\r\n", hi2c->Init.ClockSpeed);
    printf("  Duty Cycle: %s\r\n", 
           (hi2c->Init.DutyCycle == I2C_DUTYCYCLE_2) ? "2" : "16/9");
    printf("  Own Address: 0x%02lX\r\n", (unsigned long)hi2c->Init.OwnAddress1);
    printf("  Addressing Mode: %s\r\n",
           (hi2c->Init.AddressingMode == I2C_ADDRESSINGMODE_7BIT) ? "7-bit" : "10-bit");
    
    /* 7. 读取 I2C 寄存器状态 */
    printf("\nI2C Register Status:\r\n");
    printf("  CR1: 0x%04X\r\n", (unsigned int)hi2c->Instance->CR1);
    printf("  CR2: 0x%04X\r\n", (unsigned int)hi2c->Instance->CR2);
    printf("  SR1: 0x%04X\r\n", (unsigned int)hi2c->Instance->SR1);
    printf("  SR2: 0x%04X\r\n", (unsigned int)hi2c->Instance->SR2);
    
    /* 检查 PE (Peripheral Enable) 位 */
    if (hi2c->Instance->CR1 & I2C_CR1_PE) {
        printf("  ✓ I2C Peripheral is ENABLED\r\n");
    } else {
        printf("  ERROR: I2C Peripheral is DISABLED!\r\n");
        printf("  Fix: I2C not properly initialized\r\n");
    }
    
    /* 8. 测试简单的通信 */
    printf("\nTesting I2C communication...\r\n");
    printf("Scanning addresses 0x01 to 0x7F (with timeout)...\r\n");
    
    int found = 0;
    for (uint8_t addr = 0x01; addr < 0x7F; addr++) {
        /* 使用更短的超时时间，避免卡死 */
        HAL_StatusTypeDef status = HAL_I2C_IsDeviceReady(hi2c, addr << 1, 1, 2);
        
        if (status == HAL_OK) {
            printf("  Device found at 0x%02X (7-bit) / 0x%02X (8-bit)\r\n", addr, addr << 1);
            found++;
        }
        
        /* 每扫描 16 个地址打印一次进度，避免看起来卡住 */
        if (addr % 16 == 0) {
            printf("  Scanning... 0x%02X\r\n", addr);
        }
        
        /* 检测到总线异常，尝试恢复 */
        if (status == HAL_TIMEOUT || status == HAL_BUSY) {
            printf("  [0x%02X: timeout/busy, attempting bus recovery]\r\n", addr);
            
            /* 尝试软件复位 I2C */
            __HAL_I2C_DISABLE(hi2c);
            HAL_Delay(1);
            __HAL_I2C_ENABLE(hi2c);
            HAL_Delay(1);
        }
    }
    
    printf("Scan complete!\r\n");
    
    if (found == 0) {
        printf("  No devices found on I2C bus\r\n");
        printf("\nPossible causes:\r\n");
        printf("  1. No device connected\r\n");
        printf("  2. Wrong pins (should be PB6=SCL, PB7=SDA)\r\n");
        printf("  3. Missing pull-up resistors\r\n");
        printf("  4. Device powered off\r\n");
    } else {
        printf("\nTotal devices found: %d\r\n", found);
    }
    
    printf("=== End of Diagnosis ===\r\n\r\n");
}

/**
 * @brief 测试 I2C 写入能力（诊断专用）
 */
void I2C_TestWrite(I2C_HandleTypeDef *hi2c, uint8_t device_addr)
{
    printf("\n=== I2C Write Test ===\r\n");
    printf("Target device: 0x%02X\r\n", device_addr);
    
    /* 测试1: 尝试写入单个字节 */
    uint8_t test_data = 0x00;
    HAL_StatusTypeDef status;
    
    printf("\nTest 1: Write single byte (0x00)...\r\n");
    status = HAL_I2C_Master_Transmit(hi2c, device_addr, &test_data, 1, 1000);
    printf("  Status: %d ", status);
    
    if (status == HAL_OK) {
        printf("✓ SUCCESS\r\n");
    } else if (status == HAL_TIMEOUT) {
        printf("✗ TIMEOUT - Bus might be stuck\r\n");
    } else if (status == HAL_ERROR) {
        printf("✗ ERROR - Check I2C_SR1/SR2:\r\n");
        printf("    SR1: 0x%04X\r\n", (unsigned int)hi2c->Instance->SR1);
        printf("    SR2: 0x%04X\r\n", (unsigned int)hi2c->Instance->SR2);
    } else {
        printf("✗ BUSY - Peripheral busy\r\n");
    }
    
    HAL_Delay(100);
    
    /* 测试2: 尝试写入寄存器地址+数据 */
    uint8_t reg_data[2] = {0x6B, 0x00};  // PWR_MGMT_1, wake up
    printf("\nTest 2: Write register address + data...\r\n");
    status = HAL_I2C_Master_Transmit(hi2c, device_addr, reg_data, 2, 1000);
    printf("  Status: %d ", status);
    
    if (status == HAL_OK) {
        printf("✓ SUCCESS\r\n");
    } else if (status == HAL_TIMEOUT) {
        printf("✗ TIMEOUT\r\n");
    } else if (status == HAL_ERROR) {
        printf("✗ ERROR - SR1: 0x%04X, SR2: 0x%04X\r\n", 
               (unsigned int)hi2c->Instance->SR1,
               (unsigned int)hi2c->Instance->SR2);
    } else {
        printf("✗ BUSY\r\n");
    }
    
    HAL_Delay(100);
    
    /* 测试3: 使用 Mem_Write 接口 */
    uint8_t value = 0x00;
    printf("\nTest 3: Using HAL_I2C_Mem_Write...\r\n");
    status = HAL_I2C_Mem_Write(hi2c, device_addr, 0x6B, I2C_MEMADD_SIZE_8BIT, &value, 1, 1000);
    printf("  Status: %d ", status);
    
    if (status == HAL_OK) {
        printf("✓ SUCCESS - This is the method MPU6050 driver uses!\r\n");
    } else if (status == HAL_TIMEOUT) {
        printf("✗ TIMEOUT\r\n");
    } else if (status == HAL_ERROR) {
        printf("✗ ERROR - SR1: 0x%04X, SR2: 0x%04X\r\n", 
               (unsigned int)hi2c->Instance->SR1,
               (unsigned int)hi2c->Instance->SR2);
        
        /* 解析错误标志 */
        uint16_t sr1 = hi2c->Instance->SR1;
        printf("\n  Error flags:\r\n");
        if (sr1 & I2C_SR1_AF)    printf("    - AF (Acknowledge Failure) - Device not responding!\r\n");
        if (sr1 & I2C_SR1_ARLO)  printf("    - ARLO (Arbitration Lost)\r\n");
        if (sr1 & I2C_SR1_BERR)  printf("    - BERR (Bus Error)\r\n");
        if (sr1 & I2C_SR1_OVR)   printf("    - OVR (Overrun)\r\n");
        if (sr1 & I2C_SR1_PECERR) printf("    - PECERR (PEC Error)\r\n");
        if (sr1 & I2C_SR1_TIMEOUT) printf("    - TIMEOUT (SCL held low too long)\r\n");
    } else {
        printf("✗ BUSY\r\n");
    }
    
    printf("\n=== End of Write Test ===\r\n\r\n");
}

