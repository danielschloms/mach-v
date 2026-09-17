add_library(crt0 STATIC)
target_sources(crt0 PUBLIC
    crt0.S
    semihost-exit.c
)
