/* MPU6050驱动实现 */
#include "mpu6050.h"
#include <stdio.h>

/* I2C超时时间
 * NOTE: keep init tolerant, but make streaming reads fast-fail so main loop stays responsive
 * (important for UART FL protocol and OLED refresh).
 */
#define MPU6050_I2C_TIMEOUT 200

/**
 * @brief  扫描 I2C 总线上的所有设备
 * @param  hi2c: I2C句柄
 * @retval None
 */
void MPU6050_ScanI2C(I2C_HandleTypeDef *hi2c)
{
    printf("\r\n[I2C Bus Scan]\r\n");
    printf("Scanning I2C bus...\r\n");
    
    uint8_t found_devices = 0;
    
    for (uint8_t addr = 0x01; addr < 0x7F; addr++) {
        // 尝试连接设备（地址左移1位）
        if (HAL_I2C_IsDeviceReady(hi2c, addr << 1, 1, 10) == HAL_OK) {
            printf("  Found device at 0x%02X (7-bit) / 0x%02X (8-bit)\r\n", 
                   addr, addr << 1);
            found_devices++;
            
            // 特殊标注 MPU6050 可能的地址
            if (addr == 0x68 || addr == 0x69) {
                printf("    ^ This looks like MPU6050!\r\n");
            }
        }
        HAL_Delay(1);  // 短暂延迟
    }
    
    if (found_devices == 0) {
        printf("  No I2C devices found!\r\n");
        printf("  Possible issues:\r\n");
        printf("    1. Check SDA/SCL connections\r\n");
        printf("    2. Check pull-up resistors (may be needed)\r\n");
        printf("    3. Check if I2C peripheral is enabled\r\n");
    } else {
        printf("\r\nTotal devices found: %d\r\n", found_devices);
    }
    printf("------------------------\r\n\r\n");
}

/* 私有函数：写寄存器（带重试） */
static HAL_StatusTypeDef MPU6050_WriteReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t value)
{
    uint8_t data[2] = {reg, value};
    HAL_StatusTypeDef status;
    
    /* 尝试 3 次 */
    for (int retry = 0; retry < 3; retry++) {
        status = HAL_I2C_Master_Transmit(hi2c, MPU6050_ADDR, data, 2, MPU6050_I2C_TIMEOUT);
        
        if (status == HAL_OK) {
            return HAL_OK;
        }
        
        /* 失败后短暂延迟再重试 */
        HAL_Delay(10);
        printf("    [Write retry %d/3]\r\n", retry + 1);
    }
    
    return status;
}

/* 私有函数：读寄存器 */
static HAL_StatusTypeDef MPU6050_ReadReg(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t *buffer, uint16_t len)
{
    return HAL_I2C_Mem_Read(hi2c, MPU6050_ADDR, reg, I2C_MEMADD_SIZE_8BIT, buffer, len, MPU6050_I2C_TIMEOUT);
}

/**
 * @brief  测试MPU6050连接
 * @param  hi2c: I2C句柄
 * @retval HAL状态
 */
HAL_StatusTypeDef MPU6050_TestConnection(I2C_HandleTypeDef *hi2c)
{
    uint8_t who_am_i;
    HAL_StatusTypeDef status;
    
    printf("Reading WHO_AM_I register (0x75)...\r\n");
    status = MPU6050_ReadReg(hi2c, MPU6050_REG_WHO_AM_I, &who_am_i, 1);
    
    if (status == HAL_OK) {
        printf("  WHO_AM_I = 0x%02X\r\n", who_am_i);
        
        // 接受多种兼容芯片的 WHO_AM_I 值
        // 0x68 = MPU6050 (标准)
        // 0x70 = MPU6000 或兼容芯片
        // 0x71 = MPU9250
        // 0x73 = MPU9255
        if (who_am_i == 0x68 || who_am_i == 0x70 || who_am_i == 0x71 || who_am_i == 0x73) {
            printf("  ✓ Device ID recognized (0x%02X) - Compatible sensor detected\r\n", who_am_i);
            if (who_am_i == 0x70) {
                printf("  Note: Detected MPU6000 or compatible clone\r\n");
            } else if (who_am_i == 0x71 || who_am_i == 0x73) {
                printf("  Note: Detected MPU9250/9255 (has magnetometer, but we only use accel+gyro)\r\n");
            }
            return HAL_OK;
        } else {
            printf("  ✗ Device ID unrecognized! Expected 0x68/0x70, got 0x%02X\r\n", who_am_i);
            printf("  WARNING: Sensor may not be compatible!\r\n");
            return HAL_ERROR;
        }
    } else {
        printf("  ✗ Failed to read WHO_AM_I (status: %d)\r\n", status);
    }
    
    return status;
}

/**
 * @brief  初始化MPU6050
 * @param  hi2c: I2C句柄
 * @retval HAL状态
 */
HAL_StatusTypeDef MPU6050_Init(I2C_HandleTypeDef *hi2c)
{
    HAL_StatusTypeDef status;
    
    printf("\r\nMPU6050 Initialization Sequence:\r\n");
    printf("--------------------------------\r\n");
    
    /* 等待设备上电稳定 */
    printf("Step 1: Waiting for device power-up...\r\n");
    HAL_Delay(200);  // 增加延迟到 200ms
    printf("  ✓ Power-up delay complete\r\n");
    
    /* 1. 复位设备 */
    printf("Step 2: Resetting device...\r\n");
    status = MPU6050_WriteReg(hi2c, MPU6050_REG_PWR_MGMT_1, 0x80);
    if (status != HAL_OK) {
        printf("  ✗ Reset failed (status: %d)\r\n", status);
        printf("  Trying alternative: skip reset, direct wake...\r\n");
        
        /* 尝试跳过复位，直接唤醒 */
        HAL_Delay(50);
        status = MPU6050_WriteReg(hi2c, MPU6050_REG_PWR_MGMT_1, 0x00);
        if (status != HAL_OK) {
            printf("  ✗ Alternative wake also failed (status: %d)\r\n", status);
            return status;
        }
        printf("  ✓ Alternative wake successful\r\n");
        HAL_Delay(100);
    } else {
        printf("  ✓ Reset command sent\r\n");
        HAL_Delay(150);  // 增加延迟，确保复位完成
        
        /* 2. 唤醒设备，选择PLL作为时钟源 */
        printf("Step 3: Waking up device...\r\n");
        status = MPU6050_WriteReg(hi2c, MPU6050_REG_PWR_MGMT_1, 0x01);
        if (status != HAL_OK) {
            printf("  ✗ Wake-up failed (status: %d)\r\n", status);
            return status;
        }
        printf("  ✓ Device woken up\r\n");
        HAL_Delay(100);
    }
    
    /* 3. 配置采样率: 1kHz / (1 + 49) = 20Hz (与训练数据一致) */
    printf("Step 4: Configuring sample rate...\r\n");
    status = MPU6050_WriteReg(hi2c, MPU6050_REG_SMPLRT_DIV, 49);
    if (status != HAL_OK) {
        printf("  ✗ Sample rate config failed (status: %d)\r\n", status);
        return status;
    }
    printf("  ✓ Sample rate: 20Hz\r\n");
    
    /* 4. 配置数字低通滤波器: 21Hz */
    printf("Step 5: Configuring low-pass filter...\r\n");
    status = MPU6050_WriteReg(hi2c, MPU6050_REG_CONFIG, 0x04);
    if (status != HAL_OK) {
        printf("  ✗ Filter config failed (status: %d)\r\n", status);
        return status;
    }
    printf("  ✓ Low-pass filter: 21Hz\r\n");
    
    /* 5. 配置加速度计量程: ±4g (与训练数据一致) */
    printf("Step 6: Configuring accelerometer range...\r\n");
    status = MPU6050_WriteReg(hi2c, MPU6050_REG_ACCEL_CONFIG, MPU6050_ACCEL_FS_4G);
    if (status != HAL_OK) {
        printf("  ✗ Accel config failed (status: %d)\r\n", status);
        return status;
    }
    printf("  ✓ Accel range: ±4g\r\n");
    
    /* 6. 配置陀螺仪量程: ±500°/s */
    printf("Step 7: Configuring gyroscope range...\r\n");
    status = MPU6050_WriteReg(hi2c, MPU6050_REG_GYRO_CONFIG, MPU6050_GYRO_FS_500);
    if (status != HAL_OK) {
        printf("  ✗ Gyro config failed (status: %d)\r\n", status);
        return status;
    }
    printf("  ✓ Gyro range: ±500°/s\r\n");
    
    /* 7. 测试连接 */
    printf("Step 8: Testing device connection...\r\n");
    HAL_Delay(50);  // 额外延迟确保寄存器配置生效
    status = MPU6050_TestConnection(hi2c);
    
    if (status == HAL_OK) {
        printf("\r\n✓✓✓ MPU6050 initialization SUCCESS! ✓✓✓\r\n");
        printf("--------------------------------\r\n\r\n");
    } else {
        printf("\r\n✗✗✗ MPU6050 initialization FAILED! ✗✗✗\r\n");
        printf("--------------------------------\r\n\r\n");
    }
    
    return status;
}

/**
 * @brief  读取加速度计原始数据
 * @param  hi2c: I2C句柄
 * @param  ax, ay, az: 三轴加速度输出
 * @retval HAL状态
 */
HAL_StatusTypeDef MPU6050_ReadAccel(I2C_HandleTypeDef *hi2c, int16_t *ax, int16_t *ay, int16_t *az)
{
    uint8_t buffer[6];
    HAL_StatusTypeDef status;
    
    status = MPU6050_ReadReg(hi2c, MPU6050_REG_ACCEL_XOUT_H, buffer, 6);
    
    if (status == HAL_OK) {
        *ax = (int16_t)((buffer[0] << 8) | buffer[1]);
        *ay = (int16_t)((buffer[2] << 8) | buffer[3]);
        *az = (int16_t)((buffer[4] << 8) | buffer[5]);
    }
    
    return status;
}

/**
 * @brief  读取陀螺仪原始数据
 * @param  hi2c: I2C句柄
 * @param  gx, gy, gz: 三轴角速度输出
 * @retval HAL状态
 */
HAL_StatusTypeDef MPU6050_ReadGyro(I2C_HandleTypeDef *hi2c, int16_t *gx, int16_t *gy, int16_t *gz)
{
    uint8_t buffer[6];
    HAL_StatusTypeDef status;
    
    status = MPU6050_ReadReg(hi2c, MPU6050_REG_GYRO_XOUT_H, buffer, 6);
    
    if (status == HAL_OK) {
        *gx = (int16_t)((buffer[0] << 8) | buffer[1]);
        *gy = (int16_t)((buffer[2] << 8) | buffer[3]);
        *gz = (int16_t)((buffer[4] << 8) | buffer[5]);
    }
    
    return status;
}

/**
 * @brief  转换加速度计原始数据到实际值 (m/s²)
 * @param  raw_value: 原始值
 * @param  fs: 满量程配置
 * @param  accel: 实际加速度输出
 */
void MPU6050_ConvertAccel(int16_t raw_value, MPU6050_AccelFS fs, float *accel)
{
    float sensitivity;
    
    switch (fs) {
        case MPU6050_ACCEL_FS_2G:
            sensitivity = 16384.0f;
            break;
        case MPU6050_ACCEL_FS_4G:
            sensitivity = 8192.0f;
            break;
        case MPU6050_ACCEL_FS_8G:
            sensitivity = 4096.0f;
            break;
        case MPU6050_ACCEL_FS_16G:
            sensitivity = 2048.0f;
            break;
        default:
            sensitivity = 8192.0f;
    }
    
    // 转换为 m/s² (重力加速度 g = 9.8 m/s²)
    *accel = (raw_value / sensitivity) * 9.8f;
}

/**
 * @brief  转换陀螺仪原始数据到实际值 (°/s)
 * @param  raw_value: 原始值
 * @param  fs: 满量程配置
 * @param  gyro: 实际角速度输出
 */
void MPU6050_ConvertGyro(int16_t raw_value, MPU6050_GyroFS fs, float *gyro)
{
    float sensitivity;
    
    switch (fs) {
        case MPU6050_GYRO_FS_250:
            sensitivity = 131.0f;
            break;
        case MPU6050_GYRO_FS_500:
            sensitivity = 65.5f;
            break;
        case MPU6050_GYRO_FS_1000:
            sensitivity = 32.8f;
            break;
        case MPU6050_GYRO_FS_2000:
            sensitivity = 16.4f;
            break;
        default:
            sensitivity = 65.5f;
    }
    
    *gyro = raw_value / sensitivity;
}

/**
 * @brief  读取所有传感器数据并转换
 * @param  hi2c: I2C句柄
 * @param  data: 数据结构输出
 * @retval HAL状态
 */
/*HAL_StatusTypeDef MPU6050_ReadAll(I2C_HandleTypeDef *hi2c, MPU6050_Data *data)
{
    uint8_t buffer[14];
    HAL_StatusTypeDef status;
    
    // 读取所有传感器数据（加速度、温度、陀螺仪）
    status = MPU6050_ReadReg(hi2c, MPU6050_REG_ACCEL_XOUT_H, buffer, 14);
    
    if (status == HAL_OK) {
        // 解析原始数据
        data->accel_x_raw = (int16_t)((buffer[0] << 8) | buffer[1]);
        data->accel_y_raw = (int16_t)((buffer[2] << 8) | buffer[3]);
        data->accel_z_raw = (int16_t)((buffer[4] << 8) | buffer[5]);
        data->temp_raw = (int16_t)((buffer[6] << 8) | buffer[7]);
        data->gyro_x_raw = (int16_t)((buffer[8] << 8) | buffer[9]);
        data->gyro_y_raw = (int16_t)((buffer[10] << 8) | buffer[11]);
        data->gyro_z_raw = (int16_t)((buffer[12] << 8) | buffer[13]);
        
        // 转换为实际值
        MPU6050_ConvertAccel(data->accel_x_raw, MPU6050_ACCEL_FS_4G, &data->accel_x);
        MPU6050_ConvertAccel(data->accel_y_raw, MPU6050_ACCEL_FS_4G, &data->accel_y);
        MPU6050_ConvertAccel(data->accel_z_raw, MPU6050_ACCEL_FS_4G, &data->accel_z);
        
        MPU6050_ConvertGyro(data->gyro_x_raw, MPU6050_GYRO_FS_500, &data->gyro_x);
        MPU6050_ConvertGyro(data->gyro_y_raw, MPU6050_GYRO_FS_500, &data->gyro_y);
        MPU6050_ConvertGyro(data->gyro_z_raw, MPU6050_GYRO_FS_500, &data->gyro_z);
        
        // 转换温度 (°C)
        data->temperature = (data->temp_raw / 340.0f) + 36.53f;
    }
    
    return status;
}*/

HAL_StatusTypeDef MPU6050_ReadAll(I2C_HandleTypeDef *hi2c, MPU6050_Data *data) {
    uint8_t buffer[14];
    HAL_StatusTypeDef status;
    uint8_t retry = 0;
    const uint8_t max_retry = 3;

    // 重试机制
    do {
        status = HAL_I2C_Mem_Read(hi2c, MPU6050_ADDR,
                                  0x3B, 1, buffer, 14, 50);

        if (status == HAL_OK) break;

        retry++;
        if (retry < max_retry) HAL_Delay(1);

    } while (retry < max_retry);

    if (status != HAL_OK) return status;

    // 解析数据
    int16_t accel_x_raw = (int16_t)((buffer[0] << 8) | buffer[1]);
    int16_t accel_y_raw = (int16_t)((buffer[2] << 8) | buffer[3]);
    int16_t accel_z_raw = (int16_t)((buffer[4] << 8) | buffer[5]);
    int16_t temp_raw = (int16_t)((buffer[6] << 8) | buffer[7]);
    int16_t gyro_x_raw = (int16_t)((buffer[8] << 8) | buffer[9]);
    int16_t gyro_y_raw = (int16_t)((buffer[10] << 8) | buffer[11]);
    int16_t gyro_z_raw = (int16_t)((buffer[12] << 8) | buffer[13]);

    data->accel_x = accel_x_raw / 8192.0f;
    data->accel_y = accel_y_raw / 8192.0f;
    data->accel_z = accel_z_raw / 8192.0f;
    data->temperature = temp_raw / 340.0f + 36.53f;
    data->gyro_x = gyro_x_raw / 65.5f;
    data->gyro_y = gyro_y_raw / 65.5f;
    data->gyro_z = gyro_z_raw / 65.5f;

    return HAL_OK;
}

