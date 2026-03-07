#include <cstdint>
#include <decoder/decoder.hpp>
#include <sys/types.h>

namespace Instructions {
// R-Format
auto add(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] + registers[rs2];
}
auto sub(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] - registers[rs2];
}
auto logical_xor(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void {
  registers[rd] = registers[rs1] ^ registers[rs2];
}
auto logical_or(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                uint32_t rd) -> void {
  registers[rd] = registers[rs1] | registers[rs2];
}
auto logical_and(RegisterFile &registers, uint32_t rs1, uint32_t rs2,
                 uint32_t rd) -> void {
  registers[rd] = registers[rs1] & registers[rs2];
}
auto sll(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] << registers[rs2];
}
auto srl(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] >> registers[rs2];
}
auto sra(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = static_cast<int32_t>(registers[rs1]) >> registers[rs2];
}
auto slt(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = static_cast<int32_t>(registers[rs1]) <
                  static_cast<int32_t>(registers[rs2]);
}
auto sltu(RegisterFile &registers, uint32_t rs1, uint32_t rs2, uint32_t rd)
    -> void {
  registers[rd] = registers[rs1] < registers[rs2];
}
} // namespace Instructions
