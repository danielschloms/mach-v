#pragma once

#include <cpu/cpu.hpp>
#include <periphery/clint/clint.hpp>

auto init_interrupt(CPU *cpu, Clint<1> *clint) -> void;

extern "C" auto jit_update_clint() -> void;
extern "C" auto jit_handle_interrupts() -> bool;