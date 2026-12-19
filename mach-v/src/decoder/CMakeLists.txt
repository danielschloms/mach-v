set(DECODER_SOURCES
    decoder.cpp
    instructions_i.cpp
    instructions_m.cpp
    instructions_a.cpp
    instructions_c.cpp
    instructions_f.cpp
    instructions_d.cpp
    instructions_v.cpp
    instructions_v_csr.cpp
    instructions_zicsr.cpp
    instructions_zifencei.cpp
)

# Decoder & instructions for the JIT simulator, which also translate
add_library(decoder STATIC ${DECODER_SOURCES})
target_link_libraries(decoder PRIVATE jit semihosting mmu softfloat softvector)

# Decoder & instructions for the interpreting simulator
add_library(decoder-interpreted STATIC ${DECODER_SOURCES})
target_compile_definitions(decoder-interpreted PUBLIC INTERPRETED)
target_link_libraries(decoder-interpreted PRIVATE semihosting mmu softfloat softvector)
