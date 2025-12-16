/* TensorFlow Lite Micro 推理头文件 */
#ifndef TFLM_INFERENCE_H
#define TFLM_INFERENCE_H

#include "stm32f1xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 配置参数 */
#define TFLM_INPUT_SIZE 270      // 90 * 3
#define TFLM_OUTPUT_SIZE 6       // 6个类别

/* 活动类型定义 */
typedef enum {
    TFLM_ACTIVITY_WALKING = 0,
    TFLM_ACTIVITY_JOGGING = 1,
    TFLM_ACTIVITY_UPSTAIRS = 2,
    TFLM_ACTIVITY_DOWNSTAIRS = 3,
    TFLM_ACTIVITY_STANDING = 4,
    TFLM_ACTIVITY_SITTING = 5,
    TFLM_ACTIVITY_UNKNOWN = 255
} TFLM_Activity_Type;

/* 推理结果结构 */
typedef struct {
    TFLM_Activity_Type activity;
    float confidence;
    float probabilities[TFLM_OUTPUT_SIZE];
    uint32_t inference_time_ms;
} TFLM_Result;

/* 函数声明 */
int TFLM_Init(void);
void TFLM_DeInit(void);
int TFLM_RunInference(float* input_data, TFLM_Result* result);
const char* TFLM_GetActivityName(TFLM_Activity_Type activity);

/* ---- Optional hooks for federated learning demo (output layer fine-tuning) ----
 * These allow reading the last hidden vector (Dense1 output, 12-dim) and
 * updating only the final output layer (Dense 12->6) at runtime.
 */
void TFLM_GetLastDense1(float* out12);               /* 12 floats */
void TFLM_GetOutputLayer(float* w72_out, float* b6_out); /* w: 12*6 floats, b: 6 floats */
void TFLM_SetOutputLayer(const float* w72, const float* b6);

#ifdef __cplusplus
}
#endif

#endif /* TFLM_INFERENCE_H */

