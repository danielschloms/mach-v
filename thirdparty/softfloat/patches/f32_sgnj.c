#include "softfloat_patches.h"
#include "softfloat_types.h"
#include <stdbool.h>
#include <stdint.h>

#define F32_SIGN_BIT (1 << 31)

float32_t f32_sgnj(float32_t f1, float32_t f2) {
  float32_t res;
  res.v = (f1.v & ~F32_SIGN_BIT) | (f2.v & F32_SIGN_BIT);
  return res;
}

float32_t f32_sgnjn(float32_t f1, float32_t f2) {
  float32_t res;
  res.v = (f1.v & ~F32_SIGN_BIT) | (~f2.v & F32_SIGN_BIT);
  return res;
}

float32_t f32_sgnjx(float32_t f1, float32_t f2) {
  float32_t res;
  res.v = f1.v ^ (f2.v & F32_SIGN_BIT);
  return res;
}