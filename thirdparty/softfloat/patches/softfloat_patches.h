#pragma once

#include "softfloat_types.h"
#include <stdint.h>

uint_fast16_t f32_classify(float32_t a);

float32_t f32_mulSub(float32_t a, float32_t b, float32_t c);
float32_t f32_mulNSub(float32_t a, float32_t b, float32_t c);
float32_t f32_mulNAdd(float32_t a, float32_t b, float32_t c);

float32_t f32_sgnj(float32_t f1, float32_t f2);
float32_t f32_sgnjn(float32_t f1, float32_t f2);
float32_t f32_sgnjx(float32_t f1, float32_t f2);

float64_t f64_sgnj(float64_t f1, float64_t f2);
float64_t f64_sgnjn(float64_t f1, float64_t f2);
float64_t f64_sgnjx(float64_t f1, float64_t f2);