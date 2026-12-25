cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/cmake/wasm.cmake)
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE None)
endif()
project(phosphor CXX)

add_executable(demo src/main.cpp src/oldschool.cpp src/scenes3d.cpp src/post.cpp src/synth.cpp)
set_target_properties(demo PROPERTIES SUFFIX .wasm RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/web)
target_compile_options(demo PRIVATE -std=c++20 -Os -flto -ffreestanding -fno-exceptions -fno-rtti
  -fno-threadsafe-statics -ffast-math -msimd128 -mbulk-memory -Wall -Wextra)
target_link_options(demo PRIVATE -nostdlib -flto -O3 -Wl,--no-entry,--gc-sections,--strip-all
  -Wl,-z,stack-size=65536 -Wl,--Map=${CMAKE_BINARY_DIR}/demo.map)
add_custom_command(TARGET demo POST_BUILD
  COMMAND ${CMAKE_COMMAND} -DWASM=$<TARGET_FILE:demo> -DLIMIT=65536 -P ${CMAKE_SOURCE_DIR}/cmake/size.cmake
  COMMAND sh ${CMAKE_SOURCE_DIR}/tools/top.sh ${CMAKE_BINARY_DIR}/demo.map VERBATIM)
