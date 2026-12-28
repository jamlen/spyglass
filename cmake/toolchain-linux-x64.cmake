# Cross-compiles for 64-bit Linux on the Mac, with Zig's clang, which carries the Linux C library
# and its own static libc++ (ADR 0016). Needs Homebrew's zig, and llvm for llvm-ar.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

# glibc 2.31 is Ubuntu 20.04's, so the result runs there and on anything newer.
set(_target x86_64-linux-gnu.2.31)
find_program(ZIG zig PATHS /opt/homebrew/bin REQUIRED)
find_program(LLVM_AR llvm-ar PATHS /opt/homebrew/opt/llvm/bin /usr/lib/llvm-18/bin REQUIRED)
set(CMAKE_CXX_COMPILER ${ZIG} c++ -target ${_target})
set(CMAKE_AR ${LLVM_AR})
find_program(LLVM_RANLIB llvm-ranlib PATHS /opt/homebrew/opt/llvm/bin /usr/lib/llvm-18/bin REQUIRED)
set(CMAKE_RANLIB ${LLVM_RANLIB})

set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# Stripped: with libc++ inside, the symbols are most of the size.
set(CMAKE_EXE_LINKER_FLAGS_RELEASE_INIT -s)
set(CMAKE_MODULE_LINKER_FLAGS_RELEASE_INIT -s)
