#include "softfloat_patches.h"
#include "softfloat_types.h"
#include <stdbool.h>
#include <stdint.h>

#define F64_SIGN_BIT (1ul << 63)

float64_t f64_sgnj(float64_t f1, float64_t f2) {
  float64_t res;
  res.v = (f1.v & ~F64_SIGN_BIT) | (f2.v & F64_SIGN_BIT);
  return res;
}

float64_t f64_sgnjn(float64_t f1, float64_t f2) {
  float64_t res;
  res.v = (f1.v & ~F64_SIGN_BIT) | (~f2.v & F64_SIGN_BIT);
  return res;
}

float64_t f64_sgnjx(float64_t f1, float64_t f2) {
  float64_t res;
  res.v = f1.v ^ (f2.v & F64_SIGN_BIT);
  return res;
}