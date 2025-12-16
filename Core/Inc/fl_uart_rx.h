/**
 * @file fl_uart_rx.h
 * @brief UART RX interrupt ring buffer for robust framed protocol receive.
 */
#ifndef FL_UART_RX_H
#define FL_UART_RX_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Init RX interrupt for a given UART and start continuous reception. */
void FL_UartRx_Init(UART_HandleTypeDef* huart);

/* Non-blocking read: returns 1 if a byte is available, 0 otherwise. */
int FL_UartRx_ReadByte(uint8_t* out);

/* For debug */
uint32_t FL_UartRx_DroppedBytes(void);

/* To be called from USARTx_IRQHandler: drains RX bytes into ring buffer */
void FL_UartRx_IRQHandler(UART_HandleTypeDef* huart);

#ifdef __cplusplus
}
#endif

#endif /* FL_UART_RX_H */


