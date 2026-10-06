set(EXT_SOURCES
  instructions_i.cpp
  instructions_zicsr.cpp
  instructions_zifencei.cpp
  instructions_m.cpp
)
target_sources(decoder PRIVATE decoder.cpp decoder_compressed.cpp ${EXT_SOURCES})
target_sources(decoder-interpreted PRIVATE decoder.cpp decoder_compressed.cpp ${EXT_SOURCES})
