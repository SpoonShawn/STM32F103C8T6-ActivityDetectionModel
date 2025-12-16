/* I2C 诊断头文件 */
#ifndef I2C_DIAGNOSIS_H
#define I2C_DIAGNOSIS_H

#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief I2C 总线复位
 * @param hi2c I2C 句柄指针
 * @retval HAL 状态
 */
HAL_StatusTypeDef I2C_BusReset(I2C_HandleTypeDef *hi2c);

/**
 * @brief 详细的 I2C 诊断函数
 * @param hi2c I2C 句柄指针
 */
void I2C_DetailedDiagnosis(I2C_HandleTypeDef *hi2c);

/**
 * @brief 强制重新初始化 I2C
 * @param hi2c I2C 句柄指针
 * @retval HAL 状态
 */
HAL_StatusTypeDef I2C_ForceReinit(I2C_HandleTypeDef *hi2c);

/**
 * @brief 测试 I2C 写入能力（诊断专用）
 * @param hi2c I2C 句柄指针
 * @param device_addr 设备地址（8位格式）
 */
void I2C_TestWrite(I2C_HandleTypeDef *hi2c, uint8_t device_addr);

#ifdef __cplusplus
}
#endif

#endif /* I2C_DIAGNOSIS_H */

