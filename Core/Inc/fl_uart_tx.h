/**
 * @file fl_uart_tx.h
 * @brief Low-level blocking UART TX (register-based) for robust protocol sending.
 */
#ifndef FL_UART_TX_H
#define FL_UART_TX_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Blocking send using USART DR/TXE/TC. Safe to use alongside HAL_UART_Receive_IT. */
HAL_StatusTypeDef FL_UartTx_Send(UART_HandleTypeDef* huart, const uint8_t* data, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* FL_UART_TX_H */


