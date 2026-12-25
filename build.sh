#!/bin/sh
# Configure once, then build web/demo.wasm (fails if it is over 64K).
cd "$(dirname "$0")" && { [ -f build/build.ninja ] || cmake -S . -B build -G Ninja; } && cmake --build build
