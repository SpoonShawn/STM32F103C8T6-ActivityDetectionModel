/**
 * @file ssd1306.c
 * @brief SSD1306 OLED 显示屏驱动实现
 */

#include "ssd1306.h"
#include "ssd1306_fonts.h"
#include <string.h>
#include <stdio.h>

/* 全局变量 */
static I2C_HandleTypeDef *ssd1306_i2c;
static uint8_t ssd1306_buffer[SSD1306_WIDTH * SSD1306_HEIGHT / 8];
static uint8_t cursor_x = 0;
static uint8_t cursor_y = 0;

/* 内部函数 */
static void SSD1306_WriteCommand(uint8_t cmd);
static void SSD1306_WriteData(uint8_t *data, uint16_t len);

/* 初始化序列 */
static const uint8_t init_sequence[] = {
    0xAE, // Display OFF
    0x20, 0x00, // Set Memory Addressing Mode (Horizontal)
    0xB0, // Set Page Start Address
    0xC8, // Set COM Output Scan Direction
    0x00, // Set Low Column Address
    0x10, // Set High Column Address
    0x40, // Set Start Line Address
    0x81, 0xCF, // Set Contrast Control
    0xA1, // Set Segment Re-map
    0xA6, // Set Normal Display
    0xA8, 0x3F, // Set Multiplex Ratio
    0xA4, // Output RAM to Display
    0xD3, 0x00, // Set Display Offset
    0xD5, 0x80, // Set Display Clock Divide Ratio
    0xD9, 0xF1, // Set Pre-charge Period
    0xDA, 0x12, // Set COM Pins Hardware Configuration
    0xDB, 0x40, // Set VCOMH Deselect Level
    0x8D, 0x14, // Enable Charge Pump
    0xAF  // Display ON
};

/* 初始化 OLED */
bool SSD1306_Init(I2C_HandleTypeDef *hi2c) {
    ssd1306_i2c = hi2c;
    
    // 等待 OLED 稳定
    HAL_Delay(100);
    
    // 发送初始化序列
    for (uint8_t i = 0; i < sizeof(init_sequence); i++) {
        SSD1306_WriteCommand(init_sequence[i]);
    }
    
    // 清屏
    SSD1306_Clear();
    SSD1306_UpdateScreen();
    
    return true;
}

/* 写命令 */
static void SSD1306_WriteCommand(uint8_t cmd) {
    uint8_t data[2] = {0x00, cmd};  // 0x00 = Command mode
    HAL_I2C_Master_Transmit(ssd1306_i2c, SSD1306_ADDR, data, 2, 100);
}

/* 写数据 */
static void SSD1306_WriteData(uint8_t *data, uint16_t len) {
    uint8_t buffer[len + 1];
    buffer[0] = 0x40;  // 0x40 = Data mode
    memcpy(&buffer[1], data, len);
    HAL_I2C_Master_Transmit(ssd1306_i2c, SSD1306_ADDR, buffer, len + 1, 100);
}

/* 清屏 */
void SSD1306_Clear(void) {
    memset(ssd1306_buffer, 0, sizeof(ssd1306_buffer));
    cursor_x = 0;
    cursor_y = 0;
}

/* 更新显示 */
void SSD1306_UpdateScreen(void) {
    for (uint8_t page = 0; page < 8; page++) {
        SSD1306_WriteCommand(0xB0 + page);  // Set page address
        SSD1306_WriteCommand(0x00);         // Set low column address
        SSD1306_WriteCommand(0x10);         // Set high column address
        
        SSD1306_WriteData(&ssd1306_buffer[SSD1306_WIDTH * page], SSD1306_WIDTH);
    }
}

/* 绘制像素 */
void SSD1306_DrawPixel(uint8_t x, uint8_t y, SSD1306_Color color) {
    if (x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT) {
        return;
    }
    
    if (color == WHITE) {
        ssd1306_buffer[x + (y / 8) * SSD1306_WIDTH] |= (1 << (y % 8));
    } else {
        ssd1306_buffer[x + (y / 8) * SSD1306_WIDTH] &= ~(1 << (y % 8));
    }
}

/* 设置光标 */
void SSD1306_SetCursor(uint8_t x, uint8_t y) {
    cursor_x = x;
    cursor_y = y;
}

/* 绘制字符 (6x8 字体) */
void SSD1306_WriteChar(char ch, SSD1306_Font font, SSD1306_Color color) {
    if (ch < 32 || ch > 126) {
        ch = '?';
    }
    
    // 获取字体数据
    const uint8_t *font_data = Font6x8[ch - 32];
    
    // 绘制字符
    for (uint8_t i = 0; i < 6; i++) {
        uint8_t line = font_data[i];
        
        for (uint8_t j = 0; j < 8; j++) {
            if (line & (1 << j)) {
                SSD1306_DrawPixel(cursor_x + i, cursor_y + j, color);
            } else if (color == BLACK) {
                SSD1306_DrawPixel(cursor_x + i, cursor_y + j, WHITE);
            }
        }
    }
    
    cursor_x += 6;
    
    // 自动换行
    if (cursor_x >= SSD1306_WIDTH) {
        cursor_x = 0;
        cursor_y += 8;
    }
}

/* 绘制字符串 */
void SSD1306_WriteString(const char *str, SSD1306_Font font, SSD1306_Color color) {
    while (*str) {
        if (*str == '\n') {
            cursor_x = 0;
            cursor_y += 8;
        } else {
            SSD1306_WriteChar(*str, font, color);
        }
        str++;
    }
}

/* 绘制矩形 */
void SSD1306_DrawRectangle(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1306_Color color) {
    // 上下边
    for (uint8_t i = 0; i < w; i++) {
        SSD1306_DrawPixel(x + i, y, color);
        SSD1306_DrawPixel(x + i, y + h - 1, color);
    }
    
    // 左右边
    for (uint8_t i = 0; i < h; i++) {
        SSD1306_DrawPixel(x, y + i, color);
        SSD1306_DrawPixel(x + w - 1, y + i, color);
    }
}

/* 填充矩形 */
void SSD1306_FillRectangle(uint8_t x, uint8_t y, uint8_t w, uint8_t h, SSD1306_Color color) {
    for (uint8_t i = 0; i < w; i++) {
        for (uint8_t j = 0; j < h; j++) {
            SSD1306_DrawPixel(x + i, y + j, color);
        }
    }
}

/* 绘制进度条 */
void SSD1306_DrawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t progress) {
    if (progress > 100) progress = 100;
    
    // 边框
    SSD1306_DrawRectangle(x, y, w, h, WHITE);
    
    // 填充
    uint8_t fill_width = (w - 4) * progress / 100;
    if (fill_width > 0) {
        SSD1306_FillRectangle(x + 2, y + 2, fill_width, h - 4, WHITE);
    }
}

/* 显示活动识别结果 (核心功能) */
void SSD1306_DisplayActivity(const char *activity, float confidence, float *probabilities) {
    SSD1306_Clear();
    
    // 标题
    SSD1306_SetCursor(10, 0);
    SSD1306_WriteString("Activity Recog", FONT_6x8, WHITE);
    
    // 分隔线
    for (uint8_t i = 0; i < SSD1306_WIDTH; i++) {
        SSD1306_DrawPixel(i, 10, WHITE);
    }
    
    // 当前活动
    SSD1306_SetCursor(0, 14);
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "Act: %s", activity);
    SSD1306_WriteString(buffer, FONT_6x8, WHITE);
    
    // 置信度
    SSD1306_SetCursor(0, 24);
    snprintf(buffer, sizeof(buffer), "Conf: %.1f%%", confidence);
    SSD1306_WriteString(buffer, FONT_6x8, WHITE);
    
    // 进度条
    SSD1306_DrawProgressBar(0, 34, 120, 8, (uint8_t)confidence);
    
    // 概率分布 (显示前3个)
    const char *labels[] = {"Walk", "Jog", "Up", "Down", "Stand", "Sit"};
    
    SSD1306_SetCursor(0, 46);
    snprintf(buffer, sizeof(buffer), "%s:%.0f%%", labels[0], probabilities[0] * 100);
    SSD1306_WriteString(buffer, FONT_6x8, WHITE);
    
    SSD1306_SetCursor(0, 54);
    snprintf(buffer, sizeof(buffer), "%s:%.0f%% %s:%.0f%%", 
             labels[1], probabilities[1] * 100,
             labels[4], probabilities[4] * 100);
    SSD1306_WriteString(buffer, FONT_6x8, WHITE);
    
    SSD1306_UpdateScreen();
}

