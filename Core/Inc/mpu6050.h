/* MPU6050驱动头文件 */
#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f1xx_hal.h"

/* MPU6050地址定义 */
/* 0xD0 = AD0 接 GND (默认) */
/* 0xD2 = AD0 接 VCC */
/* 根据 I2C 扫描结果，设备在 0x68 (0xD0) */
#define MPU6050_ADDR 0xD0

/* MPU6050寄存器地址 */
#define MPU6050_REG_SMPLRT_DIV     0x19
#define MPU6050_REG_CONFIG         0x1A
#define MPU6050_REG_GYRO_CONFIG    0x1B
#define MPU6050_REG_ACCEL_CONFIG   0x1C
#define MPU6050_REG_ACCEL_XOUT_H   0x3B
#define MPU6050_REG_TEMP_OUT_H     0x41
#define MPU6050_REG_GYRO_XOUT_H    0x43
#define MPU6050_REG_PWR_MGMT_1     0x6B
#define MPU6050_REG_WHO_AM_I       0x75

/* 加速度计满量程范围 */
typedef enum {
    MPU6050_ACCEL_FS_2G  = 0x00,  // ±2g
    MPU6050_ACCEL_FS_4G  = 0x08,  // ±4g
    MPU6050_ACCEL_FS_8G  = 0x10,  // ±8g
    MPU6050_ACCEL_FS_16G = 0x18   // ±16g
} MPU6050_AccelFS;

/* 陀螺仪满量程范围 */
typedef enum {
    MPU6050_GYRO_FS_250  = 0x00,  // ±250°/s
    MPU6050_GYRO_FS_500  = 0x08,  // ±500°/s
    MPU6050_GYRO_FS_1000 = 0x10,  // ±1000°/s
    MPU6050_GYRO_FS_2000 = 0x18   // ±2000°/s
} MPU6050_GyroFS;

/* MPU6050数据结构 */
typedef struct {
    int16_t accel_x_raw;
    int16_t accel_y_raw;
    int16_t accel_z_raw;
    int16_t gyro_x_raw;
    int16_t gyro_y_raw;
    int16_t gyro_z_raw;
    int16_t temp_raw;
    
    float accel_x;  // 单位: m/s²
    float accel_y;
    float accel_z;
    float gyro_x;   // 单位: °/s
    float gyro_y;
    float gyro_z;
    float temperature;  // 单位: °C
} MPU6050_Data;

/* 函数声明 */
void MPU6050_ScanI2C(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef MPU6050_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef MPU6050_ReadAccel(I2C_HandleTypeDef *hi2c, int16_t *ax, int16_t *ay, int16_t *az);
HAL_StatusTypeDef MPU6050_ReadGyro(I2C_HandleTypeDef *hi2c, int16_t *gx, int16_t *gy, int16_t *gz);
HAL_StatusTypeDef MPU6050_ReadAll(I2C_HandleTypeDef *hi2c, MPU6050_Data *data);
void MPU6050_ConvertAccel(int16_t raw_value, MPU6050_AccelFS fs, float *accel);
void MPU6050_ConvertGyro(int16_t raw_value, MPU6050_GyroFS fs, float *gyro);
HAL_StatusTypeDef MPU6050_TestConnection(I2C_HandleTypeDef *hi2c);

#endif /* __MPU6050_H */

