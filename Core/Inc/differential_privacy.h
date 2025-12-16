/**
 * @file differential_privacy.h
 * @brief Minimal Differential Privacy utilities for MCU (DP-SGD style building blocks).
 *
 * Notes:
 * - This is a lightweight implementation intended for demonstration on STM32F103.
 * - Privacy accounting here is intentionally simplified (per-step Gaussian mechanism bound with basic composition).
 */
#ifndef DIFFERENTIAL_PRIVACY_H
#define DIFFERENTIAL_PRIVACY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float clip_norm;      /* C: L2 clipping threshold */
    float noise_multiplier; /* sigma: noise multiplier (std = sigma * C) */
    float delta;          /* target delta */
    float epsilon;        /* accumulated epsilon (simplified accountant) */
    uint32_t steps;       /* number of DP steps applied */
    uint32_t rng_state;   /* PRNG state */
} DP_Context;

void DP_Init(DP_Context* ctx, float clip_norm, float noise_multiplier, float delta, uint32_t seed);
void DP_ResetAccountant(DP_Context* ctx);

/* L2 clip gradient vector in-place to ||g||_2 <= clip_norm */
void DP_ClipL2(float* grad, int n, float clip_norm);

/* Add Gaussian noise N(0, (sigma*clip_norm)^2) to each element */
void DP_AddGaussianNoise(DP_Context* ctx, float* grad, int n);

/* Update epsilon with a simple per-step Gaussian mechanism bound and basic composition.
 * Per-step epsilon (approx): sqrt(2 ln(1.25/delta)) / sigma
 * epsilon_total += epsilon_step
 */
void DP_AccountStep(DP_Context* ctx);

/* Helpers */
float DP_ComputeL2Norm(const float* v, int n);

#ifdef __cplusplus
}
#endif

#endif /* DIFFERENTIAL_PRIVACY_H */


