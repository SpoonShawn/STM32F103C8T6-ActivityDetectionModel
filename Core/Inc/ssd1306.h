/**
 * @file ssd1306.h
 * @brief SSD1306 OLED 显示屏驱动 (128x64, I2C)
 * 
 * 硬件连接:
 *   OLED SCL -> STM32 PB6 (I2C1_SCL, 与 MPU6050 共享)
 *   OLED SDA -> STM32 PB7 (I2C1_SDA, 与 MPU6050 共享)
 *   OLED VCC -> 3.3V
 *   OLED GND -> GND
 */

#ifndef SSD1306_H
#define SSD1306_H

#include "stm32f1xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

/* OLED 参数 */
#define SSD1306_WIDTH   128
#define SSD1306_HEIGHT  64
#define SSD1306_ADDR    0x78  // I2C 地址 (0x3C << 1)
// 如果不工作，尝试 0x7A (0x3D << 1)

/* 字体大小 */
typedef enum {
    FONT_6x8 = 0,
    FONT_8x16
} SSD1306_Font;

/* 颜色 */
typedef enum {
    BLACK = 0,
    WHITE = 1
} SSD1306_Color;

/* 初始化 OLED */
bool SSD1306_Init(I2C_HandleTypeDef *hi2c);

/* 清屏 */
void SSD1306_Clear(void);

/* 更新显示 */
void SSD1306_UpdateScreen(void);

/* 绘制像素 */
void SSD1306_DrawPixel(uint8_t x, uint8_t y, SSD1306_Color color);

/* 绘制字符 */
void SSD1306_WriteChar(char ch, SSD1306_Font font, SSD1306_Color color);

/* 绘制字符串 */
void SSD1306_WriteString(const char *str, SSD1306_Font font, SSD1306_Color color);

/* 设置光标位置 */
void SSD1306_SetCursor(uint8_t x, uint8_t y);

/* 绘制矩形 */
void SSD1306_DrawRectangle(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1306_Color color);

/* 填充矩形 */
void SSD1306_FillRectangle(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1306_Color color);

/* 绘制进度条 */
void SSD1306_DrawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t progress);

/* 显示活动识别结果 (核心功能) */
void SSD1306_DisplayActivity(const char *activity, float confidence, float *probabilities);

#endif // SSD1306_H

