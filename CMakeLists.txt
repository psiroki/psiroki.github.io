cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_LIST_DIR}/cmake/wasm32.cmake)
endif()
project(lux C)
find_program(WASM_LD wasm-ld REQUIRED HINTS /opt/homebrew/bin /opt/homebrew/opt/lld/bin)
file(GLOB SRC CONFIGURE_DEPENDS src/*.c)

function(wasm_options TARGET)
  target_compile_options(${TARGET} PRIVATE -Os -ffreestanding -nostdlib -msimd128 -mbulk-memory
    -ffast-math -flto -fno-vectorize -fno-slp-vectorize -fno-unroll-loops -Wall -Wno-unused-function)
  target_link_options(${TARGET} PRIVATE -nostdlib -flto -fuse-ld=${WASM_LD}
    -Wl,--no-entry -Wl,--gc-sections -Wl,--strip-all -Wl,--lto-O2 -Wl,-z,stack-size=262144)
  set_target_properties(${TARGET} PROPERTIES C_STANDARD 11 SUFFIX .wasm)
endfunction()

# The demo itself: at most 65536 bytes.
add_executable(demo ${SRC})
wasm_options(demo)
set_target_properties(demo PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/web)
add_custom_command(TARGET demo POST_BUILD
  COMMAND node ${CMAKE_CURRENT_LIST_DIR}/tools/shrink.mjs $<TARGET_FILE:demo>
  COMMAND ${CMAKE_COMMAND} -DF=$<TARGET_FILE:demo> -P ${CMAKE_CURRENT_LIST_DIR}/cmake/size.cmake)
set_property(TARGET demo APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/shrink.mjs)

# Link preview image, on request: cmake --build build --target preview
# Same sources at high resolution with the title on top; no size limit, never shipped.
add_executable(preview_wasm EXCLUDE_FROM_ALL ${SRC})
wasm_options(preview_wasm)
target_compile_definitions(preview_wasm PRIVATE PREVIEW)
add_custom_target(preview
  COMMAND node ${CMAKE_CURRENT_LIST_DIR}/tools/preview.mjs $<TARGET_FILE:preview_wasm>
          ${CMAKE_CURRENT_LIST_DIR}/web/preview.jpg
  DEPENDS preview_wasm VERBATIM)
