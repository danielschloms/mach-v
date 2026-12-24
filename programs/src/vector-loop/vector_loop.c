// Vector loops, to measure the speed of the V instructions of the simulator
// (embench-iot has none). CMakeLists.txt builds one program per kernel. Each
// kernel exists twice, with vector and with scalar instructions, and the
// results have to be equal. They do not depend on VLEN.

#include <riscv_vector.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Elements per array
#define LENGTH 1024
// Rows and columns of a matrix, LENGTH = SIZE * SIZE
#define SIZE 32

// The numbers are small integers, so all results are exact, and it does not
// matter that only the vector version uses fused multiply-adds
#if defined(SAXPY) || defined(MATMUL)
typedef float element_t;
#else
typedef uint32_t element_t;
#endif

static element_t x[LENGTH] __attribute__((aligned(64)));
static element_t y[LENGTH] __attribute__((aligned(64)));
static element_t result[LENGTH] __attribute__((aligned(64)));
static element_t expected[LENGTH] __attribute__((aligned(64)));

// The kernels return the part of the result that is not in the array. They are
// not inlined, so that the compiler can't merge the repetitions.
#define KERNEL __attribute__((noinline)) static uint32_t

#if defined(MEMCPY)

KERNEL vector_kernel(element_t *out) {
  uint8_t const *src = (uint8_t const *)x;
  uint8_t *dst = (uint8_t *)out;
  for (size_t n = sizeof(x), vl; n > 0; n -= vl, src += vl, dst += vl) {
    vl = __riscv_vsetvl_e8m1(n);
    __riscv_vse8(dst, __riscv_vle8_v_u8m1(src, vl), vl);
  }
  return 0;
}

KERNEL scalar_kernel(element_t *out) {
  for (int i = 0; i < LENGTH; i++) {
    out[i] = x[i];
  }
  return 0;
}

#elif defined(SAXPY)

KERNEL vector_kernel(element_t *out) {
  for (size_t i = 0, vl; i < LENGTH; i += vl) {
    vl = __riscv_vsetvl_e32m1(LENGTH - i);
    vfloat32m1_t vx = __riscv_vle32_v_f32m1(x + i, vl);
    vfloat32m1_t vy = __riscv_vle32_v_f32m1(y + i, vl);
    __riscv_vse32(out + i, __riscv_vfmacc(vy, 3.0F, vx, vl), vl);
  }
  return 0;
}

KERNEL scalar_kernel(element_t *out) {
  for (int i = 0; i < LENGTH; i++) {
    out[i] = 3.0F * x[i] + y[i];
  }
  return 0;
}

#elif defined(DOT)

// Integers: a sum of floats would depend on the order, and so on VLEN
KERNEL vector_kernel(element_t *out) {
  (void)out;
  vuint32m1_t sum = __riscv_vmv_v_x_u32m1(0, __riscv_vsetvlmax_e32m1());
  for (size_t i = 0, vl; i < LENGTH; i += vl) {
    vl = __riscv_vsetvl_e32m1(LENGTH - i);
    vuint32m1_t vx = __riscv_vle32_v_u32m1(x + i, vl);
    vuint32m1_t vy = __riscv_vle32_v_u32m1(y + i, vl);
    // Tail undisturbed: a shorter last step keeps the other partial sums
    sum = __riscv_vmacc_tu(sum, vx, vy, vl);
  }
  vuint32m1_t zero = __riscv_vmv_s_x_u32m1(0, 1);
  return __riscv_vmv_x(__riscv_vredsum(sum, zero, __riscv_vsetvlmax_e32m1()));
}

KERNEL scalar_kernel(element_t *out) {
  (void)out;
  uint32_t sum = 0;
  for (int i = 0; i < LENGTH; i++) {
    sum += x[i] * y[i];
  }
  return sum;
}

#elif defined(MATMUL)

// out = x * y. 4 rows of the result at a time stay in registers, as in the
// kernels of BLAS libraries.
KERNEL vector_kernel(element_t *out) {
  for (int row = 0; row < SIZE; row += 4) {
    float const *a = x + row * SIZE;
    float *c = out + row * SIZE;
    for (size_t col = 0, vl; col < SIZE; col += vl) {
      vl = __riscv_vsetvl_e32m1(SIZE - col);
      vfloat32m1_t c0 = __riscv_vfmv_v_f_f32m1(0, vl);
      vfloat32m1_t c1 = c0;
      vfloat32m1_t c2 = c0;
      vfloat32m1_t c3 = c0;
      for (int k = 0; k < SIZE; k++) {
        vfloat32m1_t b = __riscv_vle32_v_f32m1(y + k * SIZE + col, vl);
        c0 = __riscv_vfmacc(c0, a[k], b, vl);
        c1 = __riscv_vfmacc(c1, a[SIZE + k], b, vl);
        c2 = __riscv_vfmacc(c2, a[2 * SIZE + k], b, vl);
        c3 = __riscv_vfmacc(c3, a[3 * SIZE + k], b, vl);
      }
      __riscv_vse32(c + col, c0, vl);
      __riscv_vse32(c + SIZE + col, c1, vl);
      __riscv_vse32(c + 2 * SIZE + col, c2, vl);
      __riscv_vse32(c + 3 * SIZE + col, c3, vl);
    }
  }
  return 0;
}

KERNEL scalar_kernel(element_t *out) {
  for (int row = 0; row < SIZE; row++) {
    for (int col = 0; col < SIZE; col++) {
      float sum = 0;
      for (int k = 0; k < SIZE; k++) {
        sum += x[row * SIZE + k] * y[k * SIZE + col];
      }
      out[row * SIZE + col] = sum;
    }
  }
  return 0;
}

#elif defined(MIXED)

// Scalar work next to integer vector instructions: a checksum of y, one step
// for every 4 elements
static inline uint32_t checksum(uint32_t sum, uint32_t value) {
  sum = (sum ^ value) + (sum << 5);
  return sum ^ (sum >> 3);
}

KERNEL vector_kernel(element_t *out) {
  uint32_t sum = 1;
  size_t summed = 0;
  for (size_t i = 0, vl; i < LENGTH; i += vl) {
    vl = __riscv_vsetvl_e32m1(LENGTH - i);
    vuint32m1_t v = __riscv_vle32_v_u32m1(x + i, vl);
    v = __riscv_vadd(v, 7, vl);
    v = __riscv_vxor(v, __riscv_vsll(v, 3, vl), vl);
    __riscv_vse32(out + i, v, vl);
    for (; summed < i + vl; summed += 4) {
      sum = checksum(sum, y[summed]);
    }
  }
  return sum;
}

KERNEL scalar_kernel(element_t *out) {
  uint32_t sum = 1;
  for (int i = 0; i < LENGTH; i++) {
    uint32_t v = x[i] + 7;
    out[i] = v ^ (v << 3);
    if (i % 4 == 0) {
      sum = checksum(sum, y[i]);
    }
  }
  return sum;
}

#endif

int main(void) {
  for (int i = 0; i < LENGTH; i++) {
    x[i] = i % 61;
    y[i] = i % 67;
  }

  uint32_t returned = 0;
  for (int i = 0; i < REPETITIONS; i++) {
    returned = vector_kernel(result);
  }
  int const ok = returned == scalar_kernel(expected) &&
                 memcmp(result, expected, sizeof(result)) == 0;
  printf("Result: %s\n", ok ? "correct" : "wrong");
  return ok ? 0 : 1;
}
