/* 手动实现的 CNN 推理 - 使用训练好的权重 */
#include "tflm_inference.h"
#include "model_weights.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

// 标准化参数（从训练数据获得）
// 原始参数（有问题）:
// static const float INPUT_MEAN[3] = {0.6608f, 7.2409f, 0.3951f};
// static const float INPUT_STD[3] = {6.8846f, 6.7517f, 4.7544f};

// 优化后的归一化参数（修复识别问题）
static const float INPUT_MEAN[3] = {0.0f, 0.0f, 0.0f};
static const float INPUT_STD[3] = {1.0f, 1.0f, 1.0f};

// 中间层缓冲区
static float conv1_output[45 * 6];  // (45, 6)
static float conv2_output[23 * 8];  // (23, 8)
static float gap_output[8];         // (8,)
static float dense1_output[12];     // (12,)

/* 可训练输出层（用于联邦学习演示：只微调最后一层 12->6） */
static float output_weights_rt[12 * 6];
static float output_bias_rt[6];

/**
 * @brief ReLU 激活函数
 */
static inline float relu(float x) {
    return (x > 0) ? x : 0;
}

/**
 * @brief Softmax 激活函数
 */
static void softmax(float* input, float* output, int size) {
    float max_val = input[0];
    for (int i = 1; i < size; i++) {
        if (input[i] > max_val) max_val = input[i];
    }
    
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        output[i] = expf(input[i] - max_val);
        sum += output[i];
    }
    
    for (int i = 0; i < size; i++) {
        output[i] /= sum;
    }
}

/**
 * @brief 1D 卷积层（手动实现）
 * 
 * @param input 输入数据 [input_length, in_channels]
 * @param output 输出数据 [output_length, out_channels]
 * @param kernel 卷积核 [kernel_size, in_channels, out_channels]
 * @param bias 偏置 [out_channels]
 * @param input_length 输入长度
 * @param in_channels 输入通道数
 * @param out_channels 输出通道数
 * @param kernel_size 卷积核大小
 * @param strides 步长
 */
static void conv1d(
    const float* input,
    float* output,
    const float* kernel,
    const float* bias,
    int input_length,
    int in_channels,
    int out_channels,
    int kernel_size,
    int strides
) {
    int output_length = (input_length + strides - 1) / strides;
    
    for (int out_pos = 0; out_pos < output_length; out_pos++) {
        for (int out_ch = 0; out_ch < out_channels; out_ch++) {
            float sum = bias[out_ch];
            
            for (int k = 0; k < kernel_size; k++) {
                int in_pos = out_pos * strides + k - kernel_size / 2;
                
                if (in_pos >= 0 && in_pos < input_length) {
                    for (int in_ch = 0; in_ch < in_channels; in_ch++) {
                        int input_idx = in_pos * in_channels + in_ch;
                        int kernel_idx = (k * in_channels + in_ch) * out_channels + out_ch;
                        sum += input[input_idx] * kernel[kernel_idx];
                    }
                }
            }
            
            output[out_pos * out_channels + out_ch] = relu(sum);
        }
    }
}

/**
 * @brief 全局平均池化
 */
static void global_average_pooling1d(
    const float* input,
    float* output,
    int length,
    int channels
) {
    for (int ch = 0; ch < channels; ch++) {
        float sum = 0.0f;
        for (int i = 0; i < length; i++) {
            sum += input[i * channels + ch];
        }
        output[ch] = sum / length;
    }
}

/**
 * @brief 全连接层
 */
static void dense(
    const float* input,
    float* output,
    const float* weights,
    const float* bias,
    int input_size,
    int output_size,
    bool use_relu
) {
    for (int i = 0; i < output_size; i++) {
        float sum = bias[i];
        for (int j = 0; j < input_size; j++) {
            sum += input[j] * weights[j * output_size + i];
        }
        output[i] = use_relu ? relu(sum) : sum;
    }
}

/**
 * @brief 标准化输入数据
 */
static void normalize_input(float* data, int size) {
    for (int i = 0; i < size / 3; i++) {
        for (int axis = 0; axis < 3; axis++) {
            int idx = i * 3 + axis;
            data[idx] = (data[idx] - INPUT_MEAN[axis]) / INPUT_STD[axis];
        }
    }
}

/**
 * @brief 初始化推理引擎
 */
int TFLM_Init(void) {
    printf("Initializing manual CNN inference engine...\r\n");
    printf("Model: Ultra-lightweight 1D CNN\r\n");
    printf("Total parameters: 356\r\n");
    printf("Model size: 1.39 KB\r\n");
    printf("Architecture:\r\n");
    printf("  Input: (90, 3)\r\n");
    printf("  Conv1D: 6 filters, kernel=5, stride=2 -> (45, 6)\r\n");
    printf("  Conv1D: 8 filters, kernel=3, stride=2 -> (23, 8)\r\n");
    printf("  GlobalAvgPool1D -> (8,)\r\n");
    printf("  Dense: 12 units, ReLU\r\n");
    printf("  Dense: 6 units, Softmax\r\n");
    printf("Ready!\r\n\r\n");

    /* 初始化可训练输出层 */
    memcpy(output_weights_rt, output_weights, sizeof(output_weights_rt));
    memcpy(output_bias_rt, output_bias, sizeof(output_bias_rt));

    return 0;
}

/**
 * @brief 运行推理
 */
int TFLM_RunInference(float* input_data, TFLM_Result* result) {
    if (input_data == NULL || result == NULL) {
        return -1;
    }
    
    uint32_t start_time = HAL_GetTick();
    
    // 1. 标准化输入
    float normalized_input[TFLM_INPUT_SIZE];
    memcpy(normalized_input, input_data, TFLM_INPUT_SIZE * sizeof(float));
    normalize_input(normalized_input, TFLM_INPUT_SIZE);
    
    // 2. Conv1D 层 1: (90, 3) -> (45, 6)
    conv1d(
        normalized_input,
        conv1_output,
        conv1_kernel,
        conv1_bias,
        90,  // input_length
        3,   // in_channels
        6,   // out_channels
        5,   // kernel_size
        2    // strides
    );
    
    // 3. Conv1D 层 2: (45, 6) -> (23, 8)
    conv1d(
        conv1_output,
        conv2_output,
        conv2_kernel,
        conv2_bias,
        45,  // input_length
        6,   // in_channels
        8,   // out_channels
        3,   // kernel_size
        2    // strides
    );
    
    // 4. GlobalAveragePooling1D: (23, 8) -> (8,)
    global_average_pooling1d(conv2_output, gap_output, 23, 8);
    
    // 5. Dense 层 1: (8,) -> (12,) with ReLU
    dense(
        gap_output,
        dense1_output,
        dense1_weights,
        dense1_bias,
        8,   // input_size
        12,  // output_size
        true // use_relu
    );
    
    // 6. Dense 层 2 (输出层): (12,) -> (6,) with Softmax
    float output_logits[6];
    dense(
        dense1_output,
        output_logits,
        output_weights_rt,
        output_bias_rt,
        12,  // input_size
        6,   // output_size
        false // no relu
    );
    
    // 7. Softmax
    softmax(output_logits, result->probabilities, 6);
    
    // 8. 找到最大概率的类别
    float max_prob = result->probabilities[0];
    int max_idx = 0;
    for (int i = 1; i < 6; i++) {
        if (result->probabilities[i] > max_prob) {
            max_prob = result->probabilities[i];
            max_idx = i;
        }
    }
    
    // 9. 填充结果
    result->activity = (TFLM_Activity_Type)max_idx;
    result->confidence = max_prob * 100.0f;
    result->inference_time_ms = HAL_GetTick() - start_time;
    
    return 0;
}

/* ---- FL hooks ---- */
void TFLM_GetLastDense1(float* out12) {
    if (!out12) return;
    memcpy(out12, dense1_output, sizeof(dense1_output));
}

void TFLM_GetOutputLayer(float* w72_out, float* b6_out) {
    if (w72_out) memcpy(w72_out, output_weights_rt, sizeof(output_weights_rt));
    if (b6_out) memcpy(b6_out, output_bias_rt, sizeof(output_bias_rt));
}

void TFLM_SetOutputLayer(const float* w72, const float* b6) {
    if (w72) memcpy(output_weights_rt, w72, sizeof(output_weights_rt));
    if (b6) memcpy(output_bias_rt, b6, sizeof(output_bias_rt));
}

/**
 * @brief 获取活动名称
 */
const char* TFLM_GetActivityName(TFLM_Activity_Type activity) {
    const char* names[] = {
        "Walking",
        "Jogging",
        "Upstairs",
        "Downstairs",
        "Standing",
        "Sitting"
    };
    
    if (activity >= 0 && activity < 6) {
        return names[activity];
    }
    return "Unknown";
}

/**
 * @brief 反初始化
 */
void TFLM_DeInit(void) {
    // 清理资源
}

