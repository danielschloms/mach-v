/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common macros for the CRT.
 */

#pragma once

#if __riscv_xlen == 32
#define SH_EXIT SYS_EXIT_EXTENDED;
#define REG uint32_t
#define SREG int32_t
#else
#define SH_EXIT SYS_EXIT;
#define REG uint64_t
#define SREG int64_t
#endif