# Builds both versions: web/nocturnia.wasm for the browser and the native game.
#   cmake -B build && cmake --build build
#   cmake --build build --target test     (or serve, for the web version on port 8080)
# The handheld toolchain has CMake 3.13, so nothing newer may be used here.
cmake_minimum_required(VERSION 3.13)
# The native game is built with gcc; clang only makes the wasm. The handheld toolchain names its
# own gcc in CC, which goes first.
if(NOT CMAKE_C_COMPILER AND NOT DEFINED ENV{CC})
  set(CMAKE_C_COMPILER gcc)
endif()
project(nocturnia C)
if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
  message(WARNING "The native game is meant to be built with gcc, not ${CMAKE_C_COMPILER_ID}")
endif()

option(RG35XX "Build for the RG35XX family and similar handhelds (set by platforms/cross_build.sh)" OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS_RELEASE "-O3")
add_compile_options(-Wall -Wextra)
if(RG35XX)
  add_compile_options(-mcpu=cortex-a53)
endif()

set(CORE_SOURCES src/city.c src/grid.c src/sim.c src/game.c)
set(CORE_HEADERS src/base.h src/core.h src/game.h src/maths.h)

# ---------------------------------------------------------------- web
# clang builds wasm by itself, so this needs no toolchain file and no second build directory.
find_program(WASM_CLANG clang)
find_program(WASM_LD NAMES wasm-ld)
if(WASM_CLANG AND WASM_LD AND NOT RG35XX)
  set(WASM ${CMAKE_SOURCE_DIR}/web/nocturnia.wasm)
  add_custom_command(OUTPUT ${WASM}
    COMMAND ${WASM_CLANG} --target=wasm32 -O3 -ffast-math -fno-math-errno -msimd128 -mbulk-memory -nostdlib -Wall -Wextra
            -Wl,--no-entry -Wl,-z,stack-size=262144 -o web/nocturnia.wasm ${CORE_SOURCES}
    DEPENDS ${CORE_SOURCES} ${CORE_HEADERS}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} COMMENT "Building web/nocturnia.wasm" VERBATIM)
  add_custom_target(wasm ALL DEPENDS ${WASM})
  add_custom_target(serve COMMAND python3 -m http.server 8080 --directory web DEPENDS wasm WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} USES_TERMINAL)
elseif(NOT RG35XX)
  message(STATUS "No clang with wasm-ld found: keeping the committed web/nocturnia.wasm")
endif()

# ---------------------------------------------------------------- native
add_library(core STATIC ${CORE_SOURCES})
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC m)

find_package(SDL2 QUIET)
find_path(GLES3_INCLUDE GLES3/gl3.h)
find_path(SDL2_TTF_INCLUDE SDL_ttf.h PATH_SUFFIXES SDL2)
find_library(SDL2_TTF_LIBRARY SDL2_ttf)
if(SDL2_FOUND AND GLES3_INCLUDE AND SDL2_TTF_INCLUDE AND SDL2_TTF_LIBRARY)
  set(SHADERS_C ${CMAKE_BINARY_DIR}/shaders_glsl.c)
  add_custom_command(OUTPUT ${SHADERS_C}
    COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_SOURCE_DIR}/web/shaders.glsl -DOUT=${SHADERS_C} -DNAME=shaders_glsl -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS web/shaders.glsl cmake/embed.cmake COMMENT "Embedding shaders.glsl" VERBATIM)
  set(FONT_C ${CMAKE_BINARY_DIR}/font_ttf.c)
  add_custom_command(OUTPUT ${FONT_C}
    COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_SOURCE_DIR}/assets/Rajdhani-SemiBold.ttf -DOUT=${FONT_C} -DNAME=font_ttf -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS assets/Rajdhani-SemiBold.ttf cmake/embed.cmake COMMENT "Embedding the font" VERBATIM)
  add_executable(nocturnia native/main.c native/play.c native/menu.c native/hud.c native/ui.c native/input.c native/settings.c native/sound.c
    native/tests.c native/world.c native/render.c native/models.c native/shaders.c native/gl.c ${SHADERS_C} ${FONT_C})
  target_include_directories(nocturnia PRIVATE native ${SDL2_INCLUDE_DIRS} ${SDL2_TTF_INCLUDE} ${GLES3_INCLUDE})
  target_link_libraries(nocturnia ${SDL2_TTF_LIBRARY})
  if(RG35XX)
    target_compile_definitions(nocturnia PRIVATE HANDHELD)     # other default settings
  endif()
  # Older SDL packages only set variables, and some leave a space at the end that CMake rejects.
  if(TARGET SDL2::SDL2)
    target_link_libraries(nocturnia core SDL2::SDL2)
  else()
    string(STRIP "${SDL2_LIBRARIES}" SDL2_LIBRARIES)
    target_link_libraries(nocturnia core ${SDL2_LIBRARIES})
  endif()
  set_target_properties(nocturnia PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/target)
elseif(RG35XX)
  message(FATAL_ERROR "SDL2, SDL2_ttf or the OpenGL ES 3 headers are missing from the toolchain")
else()
  message(STATUS "SDL2, SDL2_ttf or GLES3/gl3.h not found: building only the web version")
endif()

# ---------------------------------------------------------------- tests
find_program(NODE node)
if(NODE AND NOT RG35XX)
  enable_testing()
  add_executable(native_city test/native_city.c)
  target_link_libraries(native_city core)
  add_test(NAME city COMMAND ${NODE} test/city.mjs WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME car COMMAND ${NODE} test/car.mjs WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(NAME native COMMAND ${NODE} test/native.mjs $<TARGET_FILE:native_city> WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  if(TARGET nocturnia)
    add_test(NAME sound COMMAND nocturnia --sound check)
  endif()
endif()
