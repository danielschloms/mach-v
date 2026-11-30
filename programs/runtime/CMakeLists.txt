# Startup code, exit and trap handling. An object library, so that all of it is
# linked into every program (nothing references _start, the linker script's
# entry point, so it would not be taken from a static library).
add_library(crt0 OBJECT
    crt0.S
    semihost_exit.c
    trap_handler.c
)
