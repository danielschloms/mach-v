# target_sources(decoder PRIVATE decoder.cpp decoder_compressed.cpp)
# target_sources(decoder-interpreted PRIVATE decoder.cpp decoder_compressed.cpp)

set(EXT_SOURCES
  instructions_i.cpp
  instructions_m.cpp
  instructions_zicsr.cpp
)
target_sources(decoder PRIVATE treedecoder.cpp ${EXT_SOURCES})
target_sources(decoder-interpreted PRIVATE treedecoder.cpp ${EXT_SOURCES})
