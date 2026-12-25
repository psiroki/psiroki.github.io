# Homebrew LLVM: Apple's clang has no WebAssembly backend.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR wasm32)
set(LLVM_BIN /opt/homebrew/opt/llvm/bin CACHE PATH "Directory of a clang with the wasm32 target")
set(CMAKE_CXX_COMPILER ${LLVM_BIN}/clang++)
set(CMAKE_CXX_COMPILER_TARGET wasm32)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
