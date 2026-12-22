# Run loops

`main()` runs the program with {cpp:class}`Dbt` (mach-v) or
{cpp:class}`Interpreter` (mach-v-interpreted), which have the same interface.

## Headers

- {doc}`runner/dbt.hpp <../api/file_mach-v_include_runner_dbt.hpp>`: tiered execution: interpret, record, compile hot blocks
- {doc}`runner/interpreter.hpp <../api/file_mach-v_include_runner_interpreter.hpp>`: threaded interpreter
- {doc}`runner/exit.hpp <../api/file_mach-v_include_runner_exit.hpp>`: the end of a run: exit hook and `machine::request_exit()`
- {doc}`runner/options.hpp <../api/file_mach-v_include_runner_options.hpp>`: {cpp:struct}`JitOptions` (-O, -t, -s)
- {doc}`src/runner/trace.hpp <../api/file_mach-v_src_runner_trace.hpp>`: instruction trace (PRINT_ASM, PRINT_RW)
