/**
 * @file fl_uart_rx.c
 * @brief UART RX ring buffer + HAL callback glue.
 */
#include "fl_uart_rx.h"

#include <string.h>

/* Ring buffer size.
 * Important: SET_MODEL frame is relatively large (~319 bytes). During I2C blocking
 * windows, bytes can accumulate; use a larger ring to avoid overflow drops.
 */
#define RX_RING_SIZE 2048

static UART_HandleTypeDef* s_huart = NULL;
static volatile uint16_t s_head = 0;
static volatile uint16_t s_tail = 0;
static uint8_t s_ring[RX_RING_SIZE];
static volatile uint32_t s_dropped = 0;

static uint8_t s_rx_byte = 0;

static inline uint16_t next_idx(uint16_t i) {
    return (uint16_t)((i + 1) % RX_RING_SIZE);
}

void FL_UartRx_Init(UART_HandleTypeDef* huart) {
    s_huart = huart;
    s_head = s_tail = 0;
    s_dropped = 0;
    s_rx_byte = 0;

    if (s_huart) {
        /* Enable RXNE + ERR interrupts; actual draining happens in FL_UartRx_IRQHandler */
        __HAL_UART_ENABLE_IT(s_huart, UART_IT_RXNE);
        __HAL_UART_ENABLE_IT(s_huart, UART_IT_ERR);
    }
}

int FL_UartRx_ReadByte(uint8_t* out) {
    if (!out) return 0;
    if (s_tail == s_head) return 0;
    *out = s_ring[s_tail];
    s_tail = next_idx(s_tail);
    return 1;
}

uint32_t FL_UartRx_DroppedBytes(void) {
    return s_dropped;
}

void FL_UartRx_IRQHandler(UART_HandleTypeDef* huart) {
    if (!s_huart || !huart || huart != s_huart) return;
    USART_TypeDef* us = huart->Instance;

    /* Drain all available bytes */
    while (us->SR & USART_SR_RXNE) {
        uint8_t b = (uint8_t)(us->DR & 0xFF);
        uint16_t n = next_idx(s_head);
        if (n == s_tail) {
            s_dropped++;
        } else {
            s_ring[s_head] = b;
            s_head = n;
        }
    }

    /* Clear ORE/FE/NE by reading SR then DR (DR already read above if RXNE set).
       If ORE set without RXNE, read DR once to clear. */
    if (us->SR & (USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
        (void)us->SR;
        (void)us->DR;
    }
}


