set(EXT_SOURCES
  instructions_i.cpp
  instructions_m.cpp
  instructions_c.cpp
  instructions_f.cpp
  instructions_v.cpp
  instructions_v_csr.cpp
  instructions_zicsr.cpp
  instructions_zifencei.cpp
)

target_sources(decoder PRIVATE decoder.cpp ${EXT_SOURCES})
target_sources(decoder-interpreted PRIVATE decoder.cpp ${EXT_SOURCES})

target_link_libraries(decoder PRIVATE jit semihosting mmu softfloat softvector)
target_link_libraries(decoder-interpreted PRIVATE semihosting mmu softfloat softvector)
