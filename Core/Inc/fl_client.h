/**
 * @file fl_client.h
 * @brief Minimal federated learning client for STM32 demo.
 *
 * Strategy: train ONLY the final output layer (Dense 12->6) using embeddings from the CNN.
 * This keeps compute small and avoids backprop through Conv layers.
 */
#ifndef FL_CLIENT_H
#define FL_CLIENT_H

#include <stdint.h>
#include "stm32f1xx_hal.h"
#include "tflm_inference.h"
#include "differential_privacy.h"
#include "fl_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FL_EMBED_DIM 12
#define FL_NUM_CLASSES 6
#define FL_MODEL_FLOATS (FL_EMBED_DIM * FL_NUM_CLASSES + FL_NUM_CLASSES) /* 72 + 6 = 78 */

typedef struct {
    /* Trainable parameters (output layer only) */
    float W[FL_EMBED_DIM * FL_NUM_CLASSES]; /* row-major: [embed][class] */
    float b[FL_NUM_CLASSES];

    float lr;
    uint32_t step;

    /* DP */
    DP_Context dp;
    uint8_t dp_enabled;

    /* Label control */
    uint8_t pending_label;     /* 0..5 */
    uint8_t label_pending;     /* bool */

    /* Model apply tracking */
    uint32_t model_version;

    /* Protocol */
    FL_Proto proto;
    UART_HandleTypeDef* huart;
} FL_Client;

void FL_Client_Init(FL_Client* c, UART_HandleTypeDef* huart);

/* Called frequently from main loop to process inbound UART frames */
void FL_Client_Poll(FL_Client* c);

/* Called when a new inference window finished and TFLM_RunInference already ran.
 * If a label is pending, compute DP gradient update and send to server.
 */
void FL_Client_OnWindowDone(FL_Client* c);

/* Apply global model weights from server (78 floats: W then b) */
void FL_Client_SetModel(FL_Client* c, const float* model_78);
void FL_Client_GetModel(const FL_Client* c, float* model_78_out);

/* Configure */
void FL_Client_SetLearningRate(FL_Client* c, float lr);
void FL_Client_SetDP(FL_Client* c, uint8_t enabled, float clip_norm, float noise_multiplier, float delta, uint32_t seed);

#ifdef __cplusplus
}
#endif

#endif /* FL_CLIENT_H */


