# RISC-V Machine

## Requirements

+ `libgccjit`

## Tasks / Wishlist

+ [x] Working dynamic binary translation
+ [x] RV32I (excl. ECALL/EBREAK)
+ [ ] CSRs
+ [ ] Semihosting - WIP
+ [ ] Stable set of tests/benchmarks with proper CRT & linker setup
+ [ ] Acceptable performance for JIT execution
+ [ ] Alternative JIT backends
    + [ ] LLVM ORC
    + [ ] TCC (C strings)
    + [ ] GCC with C strings
    + [ ] LLVM with C strings
+ [ ] Support RV32GCV (Vector is ready with softvector library)
+ [ ] JIT-compiled performance estimation (adapt ETISS plugin or C++ model?)
+ [ ] Proper memory system (gem5?)
+ [ ] 64 Bit
+ [ ] Full system emulation
+ [ ] Run Doom
+ [ ] Run Linux

## Supported Architectures/Extensions

#### Base

+ [x] RV32I
+ [ ] RV32E
+ [ ] RV64I
+ [ ] RV64E

#### Extensions

+ C


