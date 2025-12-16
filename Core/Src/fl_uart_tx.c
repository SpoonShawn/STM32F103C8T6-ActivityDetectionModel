/**
 * @file fl_uart_tx.c
 * @brief Register-based UART TX implementation for STM32F1.
 */
#include "fl_uart_tx.h"

HAL_StatusTypeDef FL_UartTx_Send(UART_HandleTypeDef* huart, const uint8_t* data, uint16_t len) {
    if (!huart || !data) return HAL_ERROR;
    USART_TypeDef* us = huart->Instance;
    for (uint16_t i = 0; i < len; i++) {
        /* Wait TXE */
        while (!(us->SR & USART_SR_TXE)) {}
        us->DR = data[i];
    }
    /* Wait TC (transmission complete) */
    while (!(us->SR & USART_SR_TC)) {}
    return HAL_OK;
}


