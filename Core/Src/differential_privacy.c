/**
 * @file differential_privacy.c
 * @brief Minimal DP utilities for MCU.
 */
#include "differential_privacy.h"

#include <math.h>
#include <string.h>

/* -------- PRNG: xorshift32 -------- */
static inline uint32_t xorshift32(uint32_t* state) {
    uint32_t x = *state;
    if (x == 0) x = 0xA341316Cu; /* avoid zero lock */
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static inline float rand_uniform01(uint32_t* state) {
    /* (0,1) */
    uint32_t r = xorshift32(state);
    /* Use 24-bit mantissa */
    const float inv = 1.0f / 16777216.0f; /* 2^24 */
    float u = ((r >> 8) & 0xFFFFFFu) * inv;
    if (u <= 0.0f) u = 1e-7f;
    if (u >= 1.0f) u = 0.9999999f;
    return u;
}

/* Box-Muller transform for standard normal */
static float rand_normal01(uint32_t* state) {
    float u1 = rand_uniform01(state);
    float u2 = rand_uniform01(state);
    float r = sqrtf(-2.0f * logf(u1));
    float theta = 6.28318530718f * u2; /* 2*pi */
    return r * cosf(theta);
}

void DP_Init(DP_Context* ctx, float clip_norm, float noise_multiplier, float delta, uint32_t seed) {
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));
    ctx->clip_norm = (clip_norm > 0.0f) ? clip_norm : 1.0f;
    ctx->noise_multiplier = (noise_multiplier >= 0.0f) ? noise_multiplier : 0.0f;
    ctx->delta = (delta > 0.0f) ? delta : 1e-5f;
    ctx->epsilon = 0.0f;
    ctx->steps = 0;
    ctx->rng_state = (seed != 0) ? seed : 0xC001D00Du;
}

void DP_ResetAccountant(DP_Context* ctx) {
    if (!ctx) return;
    ctx->epsilon = 0.0f;
    ctx->steps = 0;
}

float DP_ComputeL2Norm(const float* v, int n) {
    float sum = 0.0f;
    for (int i = 0; i < n; i++) {
        float x = v[i];
        sum += x * x;
    }
    return sqrtf(sum);
}

void DP_ClipL2(float* grad, int n, float clip_norm) {
    if (!grad || n <= 0) return;
    if (clip_norm <= 0.0f) return;
    float norm = DP_ComputeL2Norm(grad, n);
    if (norm <= clip_norm) return;
    float scale = clip_norm / (norm + 1e-12f);
    for (int i = 0; i < n; i++) {
        grad[i] *= scale;
    }
}

void DP_AddGaussianNoise(DP_Context* ctx, float* grad, int n) {
    if (!ctx || !grad || n <= 0) return;
    if (ctx->noise_multiplier <= 0.0f) return;
    float std = ctx->noise_multiplier * ctx->clip_norm;
    for (int i = 0; i < n; i++) {
        float z = rand_normal01(&ctx->rng_state);
        grad[i] += std * z;
    }
}

void DP_AccountStep(DP_Context* ctx) {
    if (!ctx) return;
    ctx->steps++;
    if (ctx->noise_multiplier <= 0.0f) {
        /* No noise => no DP guarantee; keep epsilon as INF-like sentinel */
        ctx->epsilon = 1e9f;
        return;
    }
    float delta = (ctx->delta > 0.0f) ? ctx->delta : 1e-5f;
    /* Common textbook bound for Gaussian mechanism */
    float eps_step = sqrtf(2.0f * logf(1.25f / delta)) / ctx->noise_multiplier;
    ctx->epsilon += eps_step;
}


