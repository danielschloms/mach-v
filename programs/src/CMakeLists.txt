add_executable(simple simple/simple.c ${CRT_DIR}/tum_crt0.S)
add_executable(simple_asm_32 simple_asm_32/simple_asm_32.S)

target_link_options(simple PRIVATE "-T${LDSCRIPT}")
target_link_options(simple_asm_32 PRIVATE "-T${LDSCRIPT}")
