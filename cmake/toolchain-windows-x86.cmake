# 32-bit Windows, for EuroScope plugins.
set(CMAKE_SYSTEM_PROCESSOR X86)
set(_WIN_TRIPLE i686-pc-windows-msvc)
set(_WIN_LIBDIR x86)
include(${CMAKE_CURRENT_LIST_DIR}/clang-cl-windows.cmake)
