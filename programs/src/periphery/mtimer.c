#include <stdint.h>
#include <stdio.h>

// Device addresses are 32 bit addresses, sign extended to XLEN (on RV64 in the
// highest 2 GiB, see machine::device_address() of the simulator)
#define DEVICE_ADDR(address) ((uintptr_t)(intptr_t)(int32_t)(address##u))

#define CLINT_MTIME_ADDR DEVICE_ADDR(0x90000000)
#define CLINT_MTIMECMP_ADDR DEVICE_ADDR(0x90000008)
#define MS 1000000

void mti_interrupt_handler() {
  uint64_t mtime = *((uint64_t *)CLINT_MTIME_ADDR);
  uint64_t ms = mtime / MS;
  printf("Time %llu ms\n", ms);
  *((uint64_t *)CLINT_MTIMECMP_ADDR) = mtime + 1000 * MS;
  // Clear pending bit after setting new deadline
  asm volatile("csrc mip, %0" ::"r"(1UL << 7) : "memory");
}

int main() {
  // Enable mie.MTIE
  asm volatile("csrs mie, %0" ::"r"(1UL << 7) : "memory");
  // Enable global machine interrupts (mstatus.MIE)
  asm volatile("csrs mstatus, %0" ::"r"(1UL << 3) : "memory");
  while (1) {
  }
  return 0;
}