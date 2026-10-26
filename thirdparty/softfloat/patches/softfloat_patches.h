#pragma once

#include "softfloat_types.h"
#include <stdint.h>

uint_fast16_t f32_classify(float32_t a);
float32_t f32_mulSub(float32_t a, float32_t b, float32_t c);