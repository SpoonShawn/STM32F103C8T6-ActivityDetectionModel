/**
 * @file fl_protocol.h
 * @brief Simple framed binary protocol over UART for FL demo.
 *
 * Frame format (little-endian):
 *   [0]   0xA5
 *   [1]   0x5A
 *   [2]   msg_type (uint8)
 *   [3-4] payload_len (uint16)
 *   [5..] payload
 *   [..]  crc16_ccitt (uint16) over (msg_type, payload_len bytes, payload)
 */
#ifndef FL_PROTOCOL_H
#define FL_PROTOCOL_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Message types */
enum {
    FL_MSG_HELLO_REQ   = 0x01,
    FL_MSG_SET_LABEL   = 0x02,
    FL_MSG_SET_DP      = 0x03,
    FL_MSG_GET_MODEL   = 0x04,
    FL_MSG_SET_MODEL   = 0x05,
    /* Responses / client uplink */
    FL_MSG_HELLO_RSP   = 0x81,
    FL_MSG_MODEL_RSP   = 0x84,
    FL_MSG_ACK         = 0x85,
    FL_MSG_UPDATE      = 0x86
};

typedef struct {
    uint8_t type;
    uint16_t len;
    const uint8_t* payload;
} FL_MessageView;

typedef void (*FL_OnMessageFn)(const FL_MessageView* msg, void* user);

typedef struct {
    UART_HandleTypeDef* huart;
    FL_OnMessageFn on_msg;
    void* user;

    /* RX state machine */
    uint8_t state;
    uint8_t type;
    uint16_t len;
    uint16_t idx;
    uint8_t buf[768]; /* payload buffer (keep modest for STM32F103) */
    uint16_t crc;
    uint16_t crc_rx;
    uint8_t crc_lo;
} FL_Proto;

void FL_Proto_Init(FL_Proto* p, UART_HandleTypeDef* huart, FL_OnMessageFn on_msg, void* user);
void FL_Proto_PollRx(FL_Proto* p);

HAL_StatusTypeDef FL_Proto_Send(UART_HandleTypeDef* huart, uint8_t type, const void* payload, uint16_t len);

uint16_t FL_CRC16_CCITT(const uint8_t* data, uint16_t len, uint16_t init);

#ifdef __cplusplus
}
#endif

#endif /* FL_PROTOCOL_H */


