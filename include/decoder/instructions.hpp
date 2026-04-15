#include <decoder/decoder.hpp>
#include <libgccjit.h>

auto add(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto sub(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto logical_xor(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto logical_or(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                uint32_t rd) -> void;

auto logical_and(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void;

auto sll(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto srl(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto sra(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;

auto slt(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;
    
auto sltu(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void;