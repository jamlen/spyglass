# 64-bit Windows, for X-Plane plugins.
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(_WIN_TRIPLE x86_64-pc-windows-msvc)
set(_WIN_LIBDIR x86_64)
include(${CMAKE_CURRENT_LIST_DIR}/clang-cl-windows.cmake)
