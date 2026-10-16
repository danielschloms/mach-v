set(DOOM_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/doomgeneric/doomgeneric)

file(GLOB DOOM_SRC CONFIGURE_DEPENDS ${DOOM_SRC_DIR}/*.c)

# Skip the other platform-specific implementations
set(DOOM_SKIP_FILES
    doomgeneric_allegro.c
    doomgeneric_emscripten.c
    doomgeneric_linuxvt.c
    doomgeneric_sdl.c
    doomgeneric_soso.c
    doomgeneric_sosox.c
    doomgeneric_win.c
    doomgeneric_xlib.c
    # Audio backends that pull in libraries
    i_allegromusic.c
    i_allegrosound.c
    i_sdlmusic.c
    i_sdlsound.c
    # MIDI converter
    mus2mid.c
    # Does not set alpha byte (RGBA8888)
    i_video.c
)
foreach(f IN LISTS DOOM_SKIP_FILES)
    list(REMOVE_ITEM DOOM_SRC ${DOOM_SRC_DIR}/${f})
endforeach()

add_executable(doom
    ${DOOM_SRC}
    ${CMAKE_CURRENT_SOURCE_DIR}/platform.c
    ${CMAKE_CURRENT_SOURCE_DIR}/main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs.c
    ${CMAKE_CURRENT_SOURCE_DIR}/i_video_fix.c
)

target_compile_definitions(doom PRIVATE WAD_PATH=\"${CMAKE_CURRENT_SOURCE_DIR}/doomu.wad\")

target_include_directories(doom PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${DOOM_SRC_DIR}
)

target_link_libraries(doom PRIVATE crt0 c semihost gcc m)

# Doom needs a different linker script with more memory
set(DOOM_LDSCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/link_doom.ld)
target_link_options(doom PRIVATE
    "-nostartfiles"
    "-T${DOOM_LDSCRIPT}"
)

add_custom_command(TARGET doom
    POST_BUILD
    COMMAND ${CMAKE_OBJDUMP} -D doom > doom_dump.txt
)
