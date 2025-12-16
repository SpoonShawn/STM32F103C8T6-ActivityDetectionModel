/* LED 显示头文件 */
#ifndef __LED_DISPLAY_H
#define __LED_DISPLAY_H

#include "stm32f1xx_hal.h"
#include "tflm_inference.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化 LED 显示
 */
void LED_Display_Init(void);

/**
 * @brief 根据识别结果更新 LED 显示
 * @param result 识别结果
 */
void LED_Display_Update(TFLM_Result *result);

/**
 * @brief LED 闪烁任务（在主循环或定时器中调用）
 */
void LED_Display_Task(void);

/**
 * @brief 设置 LED 闪烁模式
 * @param activity 活动类型
 */
void LED_Display_SetPattern(TFLM_Activity_Type activity);

#ifdef __cplusplus
}
#endif

#endif /* __LED_DISPLAY_H */

