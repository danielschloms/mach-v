/**
 * @file
 * @author Daniel Schloms
 * @brief This header provides common macros for the CRT.
 */

#pragma once

#if __riscv_xlen == 32
#define SH_EXIT SYS_EXIT_EXTENDED;
#define IREG int32_t
#else
#define SH_EXIT SYS_EXIT;
#define IREG int64_t
#endif