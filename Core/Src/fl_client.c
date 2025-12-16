/**
 * @file fl_client.c
 * @brief Minimal FL client: trains output layer (12->6) with DP and communicates via FL protocol.
 */
#include "fl_client.h"

#include <string.h>
#include <stdio.h>
#include <math.h>

/* --- TFLM hooks we add in this change-set --- */
extern void TFLM_GetLastDense1(float* out12);               /* 12 floats */
extern void TFLM_GetOutputLayer(float* w72_out, float* b6_out);
extern void TFLM_SetOutputLayer(const float* w72, const float* b6);

static void softmax6(const float* logits, float* probs) {
    float maxv = logits[0];
    for (int i = 1; i < 6; i++) if (logits[i] > maxv) maxv = logits[i];
    float sum = 0.0f;
    for (int i = 0; i < 6; i++) {
        probs[i] = expf(logits[i] - maxv);
        sum += probs[i];
    }
    float inv = (sum > 0.0f) ? (1.0f / sum) : 0.0f;
    for (int i = 0; i < 6; i++) probs[i] *= inv;
}

static void on_proto_msg(const FL_MessageView* msg, void* user) {
    FL_Client* c = (FL_Client*)user;
    if (!c || !msg) return;

    switch (msg->type) {
        case FL_MSG_HELLO_REQ: {
            /* Enter FL mode: stop printf logs to avoid corrupting binary protocol / blocking UART */
            extern volatile uint8_t g_text_log_enabled;
            extern volatile uint8_t g_fl_mode;
            g_text_log_enabled = 0;
            g_fl_mode = 1;
            const char* s = "STM32F103_FL_CLIENT_v1";
            (void)FL_Proto_Send(c->huart, FL_MSG_HELLO_RSP, s, (uint16_t)strlen(s));
        } break;
        case FL_MSG_SET_LABEL: {
            if (msg->len >= 1) {
                uint8_t lab = msg->payload[0];
                if (lab < FL_NUM_CLASSES) {
                    c->pending_label = lab;
                    c->label_pending = 1;
                    (void)FL_Proto_Send(c->huart, FL_MSG_ACK, "LBL", 3);
                    /* Avoid heavy UART prints during binary protocol to reduce contention. */
                }
            }
        } break;
        case FL_MSG_SET_DP: {
            /* payload: float clip, float sigma, float delta */
            if (msg->len == 12) {
                float clip, sigma, delta;
                memcpy(&clip, msg->payload + 0, 4);
                memcpy(&sigma, msg->payload + 4, 4);
                memcpy(&delta, msg->payload + 8, 4);
                FL_Client_SetDP(c, 1, clip, sigma, delta, c->dp.rng_state);
                (void)FL_Proto_Send(c->huart, FL_MSG_ACK, "DP", 2);
                /* Avoid heavy UART prints during binary protocol to reduce contention. */
            }
        } break;
        case FL_MSG_GET_MODEL: {
            float model[FL_MODEL_FLOATS];
            FL_Client_GetModel(c, model);
            (void)FL_Proto_Send(c->huart, FL_MSG_MODEL_RSP, model, (uint16_t)(sizeof(model)));
        } break;
        case FL_MSG_SET_MODEL: {
            if (msg->len == sizeof(float) * FL_MODEL_FLOATS) {
                float model[FL_MODEL_FLOATS];
                memcpy(model, msg->payload, sizeof(model));
                FL_Client_SetModel(c, model);
                c->model_version++;
                (void)FL_Proto_Send(c->huart, FL_MSG_ACK, "SET", 3);
                /* Avoid heavy UART prints during binary protocol to reduce contention. */
            }
        } break;
        default:
            break;
    }
}

void FL_Client_Init(FL_Client* c, UART_HandleTypeDef* huart) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->huart = huart;
    c->lr = 0.05f;
    c->step = 0;
    c->dp_enabled = 1;
    c->model_version = 0;
    DP_Init(&c->dp, 1.0f, 1.0f, 1e-5f, 0x12345678u);
    FL_Proto_Init(&c->proto, huart, on_proto_msg, c);

    /* Initialize trainable output layer from the current inference weights */
    TFLM_GetOutputLayer(c->W, c->b);
}

void FL_Client_Poll(FL_Client* c) {
    if (!c) return;
    FL_Proto_PollRx(&c->proto);
}

void FL_Client_SetLearningRate(FL_Client* c, float lr) {
    if (!c) return;
    if (lr <= 0.0f) return;
    c->lr = lr;
}

void FL_Client_SetDP(FL_Client* c, uint8_t enabled, float clip_norm, float noise_multiplier, float delta, uint32_t seed) {
    if (!c) return;
    c->dp_enabled = enabled ? 1 : 0;
    DP_Init(&c->dp, clip_norm, noise_multiplier, delta, seed);
}

void FL_Client_SetModel(FL_Client* c, const float* model_78) {
    if (!c || !model_78) return;
    memcpy(c->W, model_78, sizeof(float) * (FL_EMBED_DIM * FL_NUM_CLASSES));
    memcpy(c->b, model_78 + (FL_EMBED_DIM * FL_NUM_CLASSES), sizeof(float) * FL_NUM_CLASSES);
    /* Apply to inference engine so predictions reflect newest global model */
    TFLM_SetOutputLayer(c->W, c->b);
}

void FL_Client_GetModel(const FL_Client* c, float* model_78_out) {
    if (!c || !model_78_out) return;
    memcpy(model_78_out, c->W, sizeof(float) * (FL_EMBED_DIM * FL_NUM_CLASSES));
    memcpy(model_78_out + (FL_EMBED_DIM * FL_NUM_CLASSES), c->b, sizeof(float) * FL_NUM_CLASSES);
}

/* Compute gradient for output layer only using last embedding h (12) and label y in [0..5].
 * loss: cross-entropy(softmax(W^T h + b), y)
 * grad_b = p - onehot(y)
 * grad_W = h outer grad_b
 */
static void compute_output_grad(const float* h12, uint8_t label, float* grad_out_78) {
    float logits[6] = {0};
    /* W is [12][6] stored row-major (embed-major) */
    /* We need W from runtime; for gradient we only need h and predicted probs.
       Here grad_out_78 layout: first 72 W-grads (same layout), then 6 b-grads. */

    /* We'll compute logits using current output layer from inference runtime via TFLM_GetOutputLayer */
    float W[72];
    float b[6];
    TFLM_GetOutputLayer(W, b);

    for (int cls = 0; cls < 6; cls++) {
        float s = b[cls];
        for (int i = 0; i < 12; i++) {
            s += h12[i] * W[i * 6 + cls];
        }
        logits[cls] = s;
    }

    float p[6];
    softmax6(logits, p);

    float gb[6];
    for (int cls = 0; cls < 6; cls++) {
        float y = (cls == (int)label) ? 1.0f : 0.0f;
        gb[cls] = p[cls] - y;
    }

    /* grad_W = h * gb */
    for (int i = 0; i < 12; i++) {
        for (int cls = 0; cls < 6; cls++) {
            grad_out_78[i * 6 + cls] = h12[i] * gb[cls];
        }
    }
    /* grad_b */
    for (int cls = 0; cls < 6; cls++) {
        grad_out_78[72 + cls] = gb[cls];
    }
}

void FL_Client_OnWindowDone(FL_Client* c) {
    if (!c) return;
    if (!c->label_pending) return;

    uint8_t label = c->pending_label;
    c->label_pending = 0;

    float h[12];
    TFLM_GetLastDense1(h);

    float grad[FL_MODEL_FLOATS];
    compute_output_grad(h, label, grad);

    if (c->dp_enabled) {
        DP_ClipL2(grad, FL_MODEL_FLOATS, c->dp.clip_norm);
        DP_AddGaussianNoise(&c->dp, grad, FL_MODEL_FLOATS);
        DP_AccountStep(&c->dp);
    }

    /* Send update payload: [label u8][step u32][epsilon f32][grad 78*f32] */
    struct __attribute__((packed)) {
        uint8_t label;
        uint32_t step;
        float epsilon;
        float grad[FL_MODEL_FLOATS];
    } pkt;

    pkt.label = label;
    pkt.step = c->step++;
    pkt.epsilon = c->dp.epsilon;
    memcpy(pkt.grad, grad, sizeof(grad));

    (void)FL_Proto_Send(c->huart, FL_MSG_UPDATE, &pkt, (uint16_t)sizeof(pkt));
    /* Avoid heavy UART prints during binary protocol to reduce contention. */

    /* After sending UPDATE, briefly prioritize receiving SET_MODEL so PC doesn't timeout waiting ACK. */
    uint32_t v0 = c->model_version;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 3000) { /* 3s window to catch SET_MODEL */
        FL_Client_Poll(c);
        if (c->model_version != v0) {
            break; /* model applied and ACK already sent in handler */
        }
        HAL_Delay(1);
    }
}


