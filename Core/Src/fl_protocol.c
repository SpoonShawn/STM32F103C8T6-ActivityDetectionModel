/**
 * @file fl_protocol.c
 * @brief Simple framed UART protocol implementation.
 */
#include "fl_protocol.h"

#include <string.h>
#include "fl_uart_rx.h"
#include "fl_uart_tx.h"

#define FL_MAGIC0 0xA5
#define FL_MAGIC1 0x5A

uint16_t FL_CRC16_CCITT(const uint8_t* data, uint16_t len, uint16_t init) {
    uint16_t crc = init;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint8_t b = 0; b < 8; b++) {
            if (crc & 0x8000) crc = (crc << 1) ^ 0x1021;
            else crc <<= 1;
        }
    }
    return crc;
}

static inline uint16_t u16_le(const uint8_t* p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static inline void u16_to_le(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

HAL_StatusTypeDef FL_Proto_Send(UART_HandleTypeDef* huart, uint8_t type, const void* payload, uint16_t len) {
    if (!huart) return HAL_ERROR;
    if (len > 768) return HAL_ERROR;

    uint8_t hdr[5];
    hdr[0] = FL_MAGIC0;
    hdr[1] = FL_MAGIC1;
    hdr[2] = type;
    u16_to_le(&hdr[3], len);

    uint16_t crc = 0xFFFF;
    crc = FL_CRC16_CCITT(&hdr[2], 3, crc); /* type + len(2) */
    if (payload && len) crc = FL_CRC16_CCITT((const uint8_t*)payload, len, crc);

    uint8_t crc_bytes[2];
    u16_to_le(crc_bytes, crc);

    /* Register-based TX to avoid HAL state conflicts with HAL_UART_Receive_IT. */
    if (FL_UartTx_Send(huart, hdr, (uint16_t)sizeof(hdr)) != HAL_OK) return HAL_ERROR;
    if (payload && len) {
        if (FL_UartTx_Send(huart, (const uint8_t*)payload, len) != HAL_OK) return HAL_ERROR;
    }
    if (FL_UartTx_Send(huart, crc_bytes, 2) != HAL_OK) return HAL_ERROR;
    return HAL_OK;
}

void FL_Proto_Init(FL_Proto* p, UART_HandleTypeDef* huart, FL_OnMessageFn on_msg, void* user) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->huart = huart;
    p->on_msg = on_msg;
    p->user = user;
    p->state = 0;
    p->crc_lo = 0;
}

static void dispatch(FL_Proto* p) {
    if (!p->on_msg) return;
    FL_MessageView mv;
    mv.type = p->type;
    mv.len = p->len;
    mv.payload = p->buf;
    p->on_msg(&mv, p->user);
}

void FL_Proto_PollRx(FL_Proto* p) {
    if (!p || !p->huart) return;
    uint8_t b;

    /* Consume bytes from IRQ-driven ring buffer */
    while (FL_UartRx_ReadByte(&b)) {

        switch (p->state) {
            case 0: /* magic0 */
                if (b == FL_MAGIC0) p->state = 1;
                break;
            case 1: /* magic1 */
                if (b == FL_MAGIC1) p->state = 2;
                else p->state = 0;
                break;
            case 2: /* type */
                p->type = b;
                p->state = 3;
                p->crc = 0xFFFF;
                p->crc = FL_CRC16_CCITT(&p->type, 1, p->crc);
                break;
            case 3: /* len lo */
                p->buf[0] = b;
                p->state = 4;
                break;
            case 4: /* len hi */
                p->buf[1] = b;
                p->len = u16_le(p->buf);
                /* update CRC with len bytes */
                p->crc = FL_CRC16_CCITT(p->buf, 2, p->crc);
                p->idx = 0;
                if (p->len > sizeof(p->buf)) {
                    /* drop frame */
                    p->state = 0;
                } else if (p->len == 0) {
                    p->state = 6; /* crc lo */
                } else {
                    p->state = 5; /* payload */
                }
                break;
            case 5: /* payload */
                p->buf[p->idx++] = b;
                if (p->idx >= p->len) {
                    p->crc = FL_CRC16_CCITT(p->buf, p->len, p->crc);
                    p->state = 6;
                }
                break;
            case 6: /* crc lo */
                p->crc_lo = b;
                p->state = 7;
                break;
            case 7: /* crc hi */
                p->crc_rx = (uint16_t)p->crc_lo | ((uint16_t)b << 8);
                if (p->crc_rx == p->crc) {
                    dispatch(p);
                }
                p->state = 0;
                break;
            default:
                p->state = 0;
                break;
        }
    }
}


