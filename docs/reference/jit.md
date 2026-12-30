# Translation (JIT)

The instruction semantics describe themselves to a `Translator`: an
{cpp:class}`isa::BlockTranslator` in the DBT build, a
{cpp:class}`NullTranslator` in the interpreter. Its base class
{cpp:class}`gccjit::GCCJIT` records a translation block into a libgccjit
function of a batch context, a child of the {cpp:class}`gccjit::JITParent`.
{cpp:class}`gccjit::StateCache` keeps guest state in locals of the function.
Finalized batches are compiled by the {cpp:class}`gccjit::BackgroundCompiler`
and entered through the {cpp:struct}`gccjit::EntryTable`.

## Headers

- {doc}`isa/translator.hpp <../api/file_mach-v_isa_riscv_include_isa_translator.hpp>`: the translator interface and `Translator`
- {doc}`architecture/guest_registers.hpp <../api/file_mach-v_isa_riscv_include_architecture_guest_registers.hpp>`: the guest registers that a called function uses
- {doc}`isa/block_translator.hpp <../api/file_mach-v_isa_riscv_include_isa_block_translator.hpp>`: {cpp:class}`isa::BlockTranslator`, the translator of RISC-V instructions
- {doc}`jit/gccjit/gccjit.hpp <../api/file_mach-v_include_jit_gccjit_gccjit.hpp>`: {cpp:class}`gccjit::GCCJIT`, the libgccjit translator
- {doc}`jit/gccjit/parent.hpp <../api/file_mach-v_include_jit_gccjit_parent.hpp>`: the parent context
- {doc}`jit/gccjit/state_cache.hpp <../api/file_mach-v_include_jit_gccjit_state_cache.hpp>`: guest state in locals of a block function
- {doc}`jit/gccjit/names.hpp <../api/file_mach-v_include_jit_gccjit_names.hpp>`: block functions, the entry table, libgccjit types
- {doc}`jit/gccjit/wrapper.hpp <../api/file_mach-v_include_jit_gccjit_wrapper.hpp>`: calls of simulator functions from translated code
- {doc}`jit/gccjit/batch.hpp <../api/file_mach-v_include_jit_gccjit_batch.hpp>`: compilation of a batch
- {doc}`jit/gccjit/background_compiler.hpp <../api/file_mach-v_include_jit_gccjit_background_compiler.hpp>`: the compiler thread
