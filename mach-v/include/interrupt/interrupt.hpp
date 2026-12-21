/**
 * @file
 * @author Daniel Schloms
 * @brief Machine timer interrupts (CLINT), also called from JIT code.
 */

#pragma once

#include <cpu/cpu.hpp>
#include <periphery/clint/clint.hpp>

/// Set the hart and the CLINT of the functions below
auto init_interrupt(CPU *cpu, Clint<1> *clint) -> void;

/// Clint::update()
extern "C" auto jit_update_clint() -> void;
/// Take a pending machine timer interrupt if enabled (mstatus.MIE): set
/// mepc, mcause and mstatus and jump to mtvec. True if taken.
extern "C" auto jit_handle_interrupts() -> bool;