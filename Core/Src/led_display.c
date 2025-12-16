/* LED 显示实现 */
#include "led_display.h"
#include "main.h"

/* LED 引脚定义（板载 LED 在 PC13） */
#define LED_PIN GPIO_PIN_13
#define LED_PORT GPIOC

/* LED 状态 */
#define LED_ON  GPIO_PIN_RESET   // 低电平点亮
#define LED_OFF GPIO_PIN_SET     // 高电平熄灭

/* 闪烁模式定义 */
typedef struct {
    uint16_t on_time_ms;      // 点亮时间（毫秒）
    uint16_t off_time_ms;     // 熄灭时间（毫秒）
    uint8_t  repeat_count;    // 重复次数（0=持续）
    uint16_t pause_time_ms;   // 停顿时间（毫秒）
} LED_Pattern;

/* 各活动类型的 LED 模式 */
static const LED_Pattern activity_patterns[] = {
    /* WALKING */    {100, 100, 0, 0},      // 快速闪烁
    /* JOGGING */    {50,  50,  0, 0},      // 极快闪烁
    /* UPSTAIRS */   {100, 100, 2, 1000},   // 闪2次，停1秒
    /* DOWNSTAIRS */ {100, 100, 3, 1000},   // 闪3次，停1秒
    /* STANDING */   {500, 500, 0, 0},      // 慢闪
    /* SITTING */    {0,   0,   0, 0}       // 常亮（特殊处理）
};

/* 私有变量 */
static TFLM_Activity_Type current_activity = TFLM_ACTIVITY_STANDING;
static uint32_t last_update_tick = 0;
static uint8_t led_state = 0;              // 0=OFF, 1=ON
static uint8_t repeat_counter = 0;
static uint8_t phase = 0;                  // 0=ON, 1=OFF, 2=PAUSE

/**
 * @brief 初始化 LED 显示
 */
void LED_Display_Init(void)
{
    /* GPIO 时钟已在 MX_GPIO_Init() 中启用 */
    
    /* 初始化 LED 为熄灭状态 */
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_OFF);
    
    last_update_tick = HAL_GetTick();
    current_activity = TFLM_ACTIVITY_STANDING;
    led_state = 0;
    repeat_counter = 0;
    phase = 0;
}

/**
 * @brief 根据识别结果更新 LED 显示
 */
void LED_Display_Update(TFLM_Result *result)
{
    if (result == NULL) return;
    
    /* 更新当前活动类型 */
    current_activity = result->activity;
    
    /* 重置状态机 */
    repeat_counter = 0;
    phase = 0;
    last_update_tick = HAL_GetTick();
}

/**
 * @brief 设置 LED 闪烁模式
 */
void LED_Display_SetPattern(TFLM_Activity_Type activity)
{
    current_activity = activity;
    repeat_counter = 0;
    phase = 0;
    last_update_tick = HAL_GetTick();
}

/**
 * @brief LED 闪烁任务（在主循环中调用）
 */
void LED_Display_Task(void)
{
    uint32_t current_tick = HAL_GetTick();
    
    /* 获取当前模式 */
    const LED_Pattern *pattern = &activity_patterns[current_activity];
    
    /* 特殊处理：Sitting = 常亮 */
    if (current_activity == TFLM_ACTIVITY_SITTING) {
        HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_ON);
        return;
    }
    
    /* 特殊处理：持续闪烁（repeat_count = 0） */
    if (pattern->repeat_count == 0) {
        /* 简单的 ON/OFF 切换 */
        if (led_state == 0) {
            /* 当前熄灭，检查是否到点亮时间 */
            if ((current_tick - last_update_tick) >= pattern->off_time_ms) {
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_ON);
                led_state = 1;
                last_update_tick = current_tick;
            }
        } else {
            /* 当前点亮，检查是否到熄灭时间 */
            if ((current_tick - last_update_tick) >= pattern->on_time_ms) {
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_OFF);
                led_state = 0;
                last_update_tick = current_tick;
            }
        }
        return;
    }
    
    /* 复杂模式：重复 N 次后停顿 */
    switch (phase) {
        case 0:  /* ON 阶段 */
            if (led_state == 0) {
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_ON);
                led_state = 1;
                last_update_tick = current_tick;
            } else {
                if ((current_tick - last_update_tick) >= pattern->on_time_ms) {
                    phase = 1;  // 进入 OFF 阶段
                    last_update_tick = current_tick;
                }
            }
            break;
            
        case 1:  /* OFF 阶段 */
            if (led_state == 1) {
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_OFF);
                led_state = 0;
                last_update_tick = current_tick;
            } else {
                if ((current_tick - last_update_tick) >= pattern->off_time_ms) {
                    repeat_counter++;
                    if (repeat_counter >= pattern->repeat_count) {
                        phase = 2;  // 进入 PAUSE 阶段
                        repeat_counter = 0;
                    } else {
                        phase = 0;  // 继续下一次闪烁
                    }
                    last_update_tick = current_tick;
                }
            }
            break;
            
        case 2:  /* PAUSE 阶段 */
            if ((current_tick - last_update_tick) >= pattern->pause_time_ms) {
                phase = 0;  // 重新开始
                last_update_tick = current_tick;
            }
            break;
    }
}

