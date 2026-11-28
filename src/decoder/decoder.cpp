// AUTO-GENERATED (then split into decode_lookup + handlers) 2026-10-28
// 13:47:21.787307+00:00 Extensions {'rv_zifencei', 'rv_zicsr', 'rv32_i',
// 'rv32_c', 'rv_system', 'rv_m', 'rv_c', 'rv_i'}

#include <architecture/riscv.hpp>
#include <cpu/cpu.hpp>
#include <cstdlib>
#include <decoder/decoder_util.hpp>
#include <decoder/instructions.hpp>
#include <jit/gccjit/gccjit.hpp>
#include <mmu/mmu.hpp>
#include <utility/utility.hpp>
#ifdef PRINT_ASM
#include <format>
#include <string>
#endif

// --- Decode cache & threaded dispatch (interpreter only) ---

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
DecodeCache decode_cache{};

auto decode_cache_init() -> void {
  auto const ranges = MMU::get_direct_access_ranges();
  decode_cache.base = ranges.exec_begin;
  decode_cache.size = ranges.exec_end - ranges.exec_begin;
  // calloc, so only pages for code that is actually executed get backed. Never
  // freed, as it lives for the whole simulation.
  // NOLINTNEXTLINE(cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory)
  decode_cache.entries = static_cast<DecodeCache::Entry *>(
      std::calloc(decode_cache.size / 2, sizeof(DecodeCache::Entry)));
  if (decode_cache.entries == nullptr) {
    decode_cache.size = 0;
  }
}

// In the interpreter, each handler directly tail calls the handler of the next
// instruction if it is in the decode cache ("threaded" dispatch), instead of
// returning to the main loop. Guaranteed tail calls keep the stack flat.
#if defined(INTERPRETED) && !defined(PRINT_ASM) && !defined(INTERRUPTS)
#if defined(__clang__)
#define MACHV_MUSTTAIL [[clang::musttail]]
#define MACHV_THREADED_DISPATCH
#elif defined(__has_cpp_attribute)
#if __has_cpp_attribute(gnu::musttail)
#define MACHV_MUSTTAIL [[gnu::musttail]]
#define MACHV_THREADED_DISPATCH
#endif
#endif
#endif

namespace {

#ifdef MACHV_THREADED_DISPATCH
[[gnu::always_inline]] inline auto
dispatch_next(CPU &cpu, gccjit::GCCJIT &jit,
              [[maybe_unused]] Instruction const insn) -> void {
  // Fall back to the main loop on exit, uncached or out of range PCs
  if (cpu.exit) {
    return;
  }
  auto const offset = cpu.pc - decode_cache.base;
  if (offset >= decode_cache.size || (offset & 1U) != 0U) {
    return;
  }
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  auto const &entry = decode_cache.entries[offset >> 1U];
  if (entry.handler == nullptr) {
    return;
  }
  cpu.instruction_count++;
  MACHV_MUSTTAIL return entry.handler(cpu, jit, entry.insn);
}
#define MACHV_DISPATCH_NEXT()                                                  \
  MACHV_MUSTTAIL return dispatch_next(cpu, jit, insn)
#else
#define MACHV_DISPATCH_NEXT() (void)0
#endif

// Executes an illegal instruction, which is currently ignored
auto handler_illegal([[maybe_unused]] CPU &cpu,
                     [[maybe_unused]] gccjit::GCCJIT &jit,
                     [[maybe_unused]] Instruction const insn) -> void {}

auto handler_auipc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_auipc(cpu, jit, extract_rd(insn), extract_imm20(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_jal(cpu, jit, extract_rd(insn), extract_jimm20(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_jalr(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lui(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_lui(cpu, jit, extract_rd(insn), extract_imm20(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_add(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_add(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_and(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_and(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_div(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_div(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_divu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_divu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_mul(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_mul(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_mulh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_mulh(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_mulhsu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_mulhsu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_mulhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_mulhu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_or(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_or(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_rem(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_rem(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_remu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_remu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sll(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_sll(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_slt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_slt(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_sltu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sra(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_sra(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_srl(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_srl(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sub(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_sub(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_xor(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_xor(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_rs2(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_addi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_addi(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_andi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_andi(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_ori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_ori(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_slli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_slli(cpu, jit, extract_rd(insn), extract_rs1(insn),
            extract_shamtw(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_slti(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_slti(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sltiu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_sltiu(cpu, jit, extract_rd(insn), extract_rs1(insn),
             extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_xori(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_xori(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_srai(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_srai(cpu, jit, extract_rd(insn), extract_rs1(insn),
            extract_shamtw(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_srli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_srli(cpu, jit, extract_rd(insn), extract_rs1(insn),
            extract_shamtw(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_beq(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_beq(cpu, jit, extract_rs1(insn), extract_rs2(insn),
           extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_bge(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_bge(cpu, jit, extract_rs1(insn), extract_rs2(insn),
           extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_bgeu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_bgeu(cpu, jit, extract_rs1(insn), extract_rs2(insn),
            extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_blt(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_blt(cpu, jit, extract_rs1(insn), extract_rs2(insn),
           extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_bltu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_bltu(cpu, jit, extract_rs1(insn), extract_rs2(insn),
            extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_bne(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_bne(cpu, jit, extract_rs1(insn), extract_rs2(insn),
           extract_bimm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrc(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrc(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrci(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrci(cpu, jit, extract_rd(insn), extract_csr(insn),
              extract_zimm5(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrs(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrs(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrsi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrsi(cpu, jit, extract_rd(insn), extract_csr(insn),
              extract_zimm5(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrw(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_csr(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_csrrwi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_csrrwi(cpu, jit, extract_rd(insn), extract_csr(insn),
              extract_zimm5(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_ebreak(cpu, jit);
  MACHV_DISPATCH_NEXT();
}

auto handler_ecall(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_ecall(cpu, jit);
  MACHV_DISPATCH_NEXT();
}

auto handler_mret(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_mret(cpu, jit);
  MACHV_DISPATCH_NEXT();
}

auto handler_wfi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_wfi(cpu, jit);
  MACHV_DISPATCH_NEXT();
}

auto handler_fence(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_fence(cpu, jit, extract_fm(insn), extract_pred(insn), extract_succ(insn),
             extract_rs1(insn), extract_rd(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_fence_i(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                     [[maybe_unused]] Instruction const insn) -> void {
  insn_fence_i(cpu, jit, extract_imm12(insn), extract_rs1(insn),
               extract_rd(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_lb(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lbu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_lbu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_lh(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lhu(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_lhu(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_lw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_lw(cpu, jit, extract_rd(insn), extract_rs1(insn), extract_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sb(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_sb(cpu, jit, extract_rs1(insn), extract_rs2(insn),
          extract_imm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sh(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_sh(cpu, jit, extract_rs1(insn), extract_rs2(insn),
          extract_imm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_sw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                [[maybe_unused]] Instruction const insn) -> void {
  insn_sw(cpu, jit, extract_rs1(insn), extract_rs2(insn),
          extract_imm12hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_lwsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_lwsp(cpu, jit, extract_rd_n0(insn), extract_c_uimm8sphilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_slli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_slli(cpu, jit, extract_rd_rs1_n0(insn), extract_c_nzuimm6hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_swsp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_swsp(cpu, jit, extract_c_rs2(insn), extract_c_uimm8sp_s(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_ebreak(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                      [[maybe_unused]] Instruction const insn) -> void {
  insn_c_ebreak(cpu, jit);
  MACHV_DISPATCH_NEXT();
}

auto handler_c_jalr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_jalr(cpu, jit, extract_c_rs1_n0(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_jr(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_jr(cpu, jit, extract_rs1_n0(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_add(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_add(cpu, jit, extract_rd_rs1_n0(insn), extract_c_rs2_n0(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_mv(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_mv(cpu, jit, extract_rd_n0(insn), extract_c_rs2_n0(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_nop(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_nop(cpu, jit, extract_c_nzimm6hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_addi16sp(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                        [[maybe_unused]] Instruction const insn) -> void {
  insn_c_addi16sp(cpu, jit, extract_c_nzimm10hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_addi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_addi(cpu, jit, extract_rd_rs1_n0(insn), extract_c_nzimm6hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_lui(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_lui(cpu, jit, extract_rd_n2(insn), extract_c_nzimm18hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_beqz(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_beqz(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_bnez(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_bnez(cpu, jit, extract_rs1_p(insn), extract_c_bimm9hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_j(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                 [[maybe_unused]] Instruction const insn) -> void {
  insn_c_j(cpu, jit, extract_c_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_jal(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_jal(cpu, jit, extract_c_imm12(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_li(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_li(cpu, jit, extract_rd_n0(insn), extract_c_imm6hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_andi(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_andi(cpu, jit, extract_rd_rs1_p(insn), extract_c_imm6hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_srai(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_srai(cpu, jit, extract_rd_rs1_p(insn), extract_c_nzuimm5(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_srli(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                    [[maybe_unused]] Instruction const insn) -> void {
  insn_c_srli(cpu, jit, extract_rd_rs1_p(insn), extract_c_nzuimm5(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_and(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_and(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_or(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_or(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_sub(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_sub(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_xor(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                   [[maybe_unused]] Instruction const insn) -> void {
  insn_c_xor(cpu, jit, extract_rd_rs1_p(insn), extract_rs2_p(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_addi4spn(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                        [[maybe_unused]] Instruction const insn) -> void {
  insn_c_addi4spn(cpu, jit, extract_rd_p(insn), extract_c_nzuimm10(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_lw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_lw(cpu, jit, extract_rd_p(insn), extract_rs1_p(insn),
            extract_c_uimm7hilo(insn));
  MACHV_DISPATCH_NEXT();
}

auto handler_c_sw(CPU &cpu, [[maybe_unused]] gccjit::GCCJIT &jit,
                  [[maybe_unused]] Instruction const insn) -> void {
  insn_c_sw(cpu, jit, extract_rs1_p(insn), extract_rs2_p(insn),
            extract_c_uimm7hilo(insn));
  MACHV_DISPATCH_NEXT();
}

} // namespace

auto decode_lookup(Instruction const insn) -> DecodeHandler {

  switch (extract_bits(insn, 0, 2)) {
  case 0x3:
    switch (extract_bits(insn, 2, 5)) {
    // Decided at depth 1
    case 0x5:
      return &handler_auipc;
    case 0x1b:
      return &handler_jal;
    case 0x19:
      return &handler_jalr;
    case 0xd:
      return &handler_lui;
    case 0xc:
      switch (extract_bits(insn, 12, 3) | (extract_bits(insn, 25, 7) << 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_add;
      case 0x7:
        return &handler_and;
      case 0xc:
        return &handler_div;
      case 0xd:
        return &handler_divu;
      case 0x8:
        return &handler_mul;
      case 0x9:
        return &handler_mulh;
      case 0xa:
        return &handler_mulhsu;
      case 0xb:
        return &handler_mulhu;
      case 0x6:
        return &handler_or;
      case 0xe:
        return &handler_rem;
      case 0xf:
        return &handler_remu;
      case 0x1:
        return &handler_sll;
      case 0x2:
        return &handler_slt;
      case 0x3:
        return &handler_sltu;
      case 0x105:
        return &handler_sra;
      case 0x5:
        return &handler_srl;
      case 0x100:
        return &handler_sub;
      case 0x4:
        return &handler_xor;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x4:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_addi;
      case 0x7:
        return &handler_andi;
      case 0x6:
        return &handler_ori;
      case 0x1:
        return &handler_slli;
      case 0x2:
        return &handler_slti;
      case 0x3:
        return &handler_sltiu;
      case 0x4:
        return &handler_xori;
      case 0x5:
        switch (extract_bits(insn, 25, 7)) {
        // Decided at depth 3
        case 0x20:
          return &handler_srai;
        case 0x0:
          return &handler_srli;
        default:
          // Illegal instruction
          return &handler_illegal;
        }
        return &handler_illegal;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x18:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_beq;
      case 0x5:
        return &handler_bge;
      case 0x7:
        return &handler_bgeu;
      case 0x4:
        return &handler_blt;
      case 0x6:
        return &handler_bltu;
      case 0x1:
        return &handler_bne;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x1c:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x3:
        return &handler_csrrc;
      case 0x7:
        return &handler_csrrci;
      case 0x2:
        return &handler_csrrs;
      case 0x6:
        return &handler_csrrsi;
      case 0x1:
        return &handler_csrrw;
      case 0x5:
        return &handler_csrrwi;
      case 0x0:
        switch (extract_bits(insn, 7, 5) | (extract_bits(insn, 15, 17) << 5)) {
        // Decided at depth 3
        case 0x400:
          return &handler_ebreak;
        case 0x0:
          return &handler_ecall;
        case 0xc0800:
          return &handler_mret;
        case 0x41400:
          return &handler_wfi;
        default:
          // Illegal instruction
          return &handler_illegal;
        }
        return &handler_illegal;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x3:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_fence;
      case 0x1:
        return &handler_fence_i;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x0:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_lb;
      case 0x4:
        return &handler_lbu;
      case 0x1:
        return &handler_lh;
      case 0x5:
        return &handler_lhu;
      case 0x2:
        return &handler_lw;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    case 0x8:
      switch (extract_bits(insn, 12, 3)) {
      // Decided at depth 2
      case 0x0:
        return &handler_sb;
      case 0x1:
        return &handler_sh;
      case 0x2:
        return &handler_sw;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    default:
      // Illegal instruction
      return &handler_illegal;
    }
    return &handler_illegal;
  case 0x2:
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x2:
      return &handler_c_lwsp;
    case 0x0:
      return &handler_c_slli;
    case 0x6:
      return &handler_c_swsp;
    case 0x4:
      if ((insn & 0xffff) == 0x9002) {
        return &handler_c_ebreak;
      }
      if ((insn & 0xf07f) == 0x9002) {
        return &handler_c_jalr;
      }
      if ((insn & 0xf07f) == 0x8002) {
        return &handler_c_jr;
      }
      if ((insn & 0xf003) == 0x9002) {
        return &handler_c_add;
      }
      if ((insn & 0xf003) == 0x8002) {
        return &handler_c_mv;
      }
      switch (extract_bits(insn, 12, 1)) {
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    default:
      // Illegal instruction
      return &handler_illegal;
    }
    return &handler_illegal;
  case 0x1:
    if ((insn & 0xef83) == 0x1) {
      return &handler_c_nop;
    }
    if ((insn & 0xef83) == 0x6101) {
      return &handler_c_addi16sp;
    }
    if ((insn & 0xe003) == 0x1) {
      return &handler_c_addi;
    }
    if ((insn & 0xe003) == 0x6001) {
      return &handler_c_lui;
    }
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x6:
      return &handler_c_beqz;
    case 0x7:
      return &handler_c_bnez;
    case 0x5:
      return &handler_c_j;
    case 0x1:
      return &handler_c_jal;
    case 0x2:
      return &handler_c_li;
    case 0x4:
      switch (extract_bits(insn, 10, 2)) {
      // Decided at depth 2
      case 0x2:
        return &handler_c_andi;
      case 0x1:
        return &handler_c_srai;
      case 0x0:
        return &handler_c_srli;
      case 0x3:
        switch (extract_bits(insn, 5, 2) | (extract_bits(insn, 12, 1) << 2)) {
        // Decided at depth 3
        case 0x3:
          return &handler_c_and;
        case 0x2:
          return &handler_c_or;
        case 0x0:
          return &handler_c_sub;
        case 0x1:
          return &handler_c_xor;
        default:
          // Illegal instruction
          return &handler_illegal;
        }
        return &handler_illegal;
      default:
        // Illegal instruction
        return &handler_illegal;
      }
      return &handler_illegal;
    default:
      // Illegal instruction
      return &handler_illegal;
    }
    return &handler_illegal;
  case 0x0:
    switch (extract_bits(insn, 13, 3)) {
    // Decided at depth 1
    case 0x0:
      return &handler_c_addi4spn;
    case 0x2:
      return &handler_c_lw;
    case 0x6:
      return &handler_c_sw;
    default:
      // Illegal instruction
      return &handler_illegal;
    }
    return &handler_illegal;
  default:
    // Illegal instruction
    return &handler_illegal;
  }
}

auto decode(CPU &cpu, gccjit::GCCJIT &jit, Instruction const insn) -> void {

#ifdef PRINT_ASM
  auto const compressed = (insn & 3) != 3;
  if (compressed) {
    cpu.asm_string = std::format("{:08x}    {:04x}", cpu.pc, insn);
  } else {
    cpu.asm_string = std::format("{:08x}    {:08x}", cpu.pc, insn);
  }
#endif
  decode_lookup(insn)(cpu, jit, insn);
}
