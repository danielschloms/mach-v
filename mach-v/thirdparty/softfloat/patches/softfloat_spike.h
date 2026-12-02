#pragma once

// Functions of spike's softfloat (riscv-isa-sim) that Berkeley SoftFloat 3e
// lacks. Implemented in spike/ (copied from spike) and f32_classify.c.
// Needed by softvector, see its SOFTVECTOR_SOFTFLOAT_EXT_HEADER.

#include "softfloat_types.h"
#include <stdbool.h>
#include <stdint.h>

uint_fast16_t f16_classify(float16_t a);
uint_fast16_t f32_classify(float32_t a);
uint_fast16_t f64_classify(float64_t a);

int_fast16_t f16_to_i16(float16_t a, uint_fast8_t roundingMode, bool exact);
uint_fast16_t f16_to_ui16(float16_t a, uint_fast8_t roundingMode, bool exact);
int_fast16_t f32_to_i16(float32_t a, uint_fast8_t roundingMode, bool exact);
uint_fast16_t f32_to_ui16(float32_t a, uint_fast8_t roundingMode, bool exact);

float16_t f16_max(float16_t a, float16_t b);
float16_t f16_min(float16_t a, float16_t b);
float32_t f32_max(float32_t a, float32_t b);
float32_t f32_min(float32_t a, float32_t b);
float64_t f64_max(float64_t a, float64_t b);
float64_t f64_min(float64_t a, float64_t b);

float16_t f16_rsqrte7(float16_t in);
float16_t f16_recip7(float16_t in);
float32_t f32_rsqrte7(float32_t in);
float32_t f32_recip7(float32_t in);
float64_t f64_rsqrte7(float64_t in);
float64_t f64_recip7(float64_t in);
