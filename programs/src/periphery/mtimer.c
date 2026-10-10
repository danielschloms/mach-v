#include <stdint.h>
#include <stdio.h>

#define CLINT_MTIME_ADDR 0x90000000
#define CLINT_MTIMECMP_ADDR 0x90000008
#define MS 1000000

void mti_interrupt_handler() {
  asm volatile("csrc mip, %0" ::"r"(1UL << 7) : "memory");
  uint64_t mtime = *((uint64_t *)CLINT_MTIME_ADDR);
  uint64_t ms = mtime / MS;
  printf("Time %llu ms\n", ms);
  *((uint64_t *)CLINT_MTIMECMP_ADDR) = mtime + 1000 * MS;
  asm volatile("csrs mie, %0" ::"r"(1UL << 7) : "memory");
}

int main() {
  // Enable mie.mtie
  asm volatile("csrs mie, %0" ::"r"(1UL << 7) : "memory");
  while (1) {
  }
  return 0;
}