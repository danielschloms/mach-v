set(EXT_SOURCES
  instructions_i.cpp
  instructions_m.cpp
  instructions_c.cpp
  instructions_f.cpp
  instructions_zicsr.cpp
  instructions_zifencei.cpp
)

target_sources(decoder PRIVATE decoder.cpp decoder_c.cpp ${EXT_SOURCES})
target_sources(decoder-interpreted PRIVATE decoder.cpp decoder_c.cpp ${EXT_SOURCES})

target_link_libraries(decoder PRIVATE jit semihosting mmu softfloat)
target_link_libraries(decoder-interpreted PRIVATE jit semihosting mmu softfloat)
