# Cross-compiles a Windows DLL on the Mac (ADR 0003 rule 6): clang-cl and lld-link from
# Homebrew, against the MSVC CRT and Windows SDK that `xwin splat` unpacks. XWIN_DIR points at
# that splat (default ~/.xwin). xwin ships only the release CRT, so build with Release.
# Included by toolchain-windows-x86.cmake (EuroScope) and toolchain-windows-x64.cmake (X-Plane),
# which set _WIN_TRIPLE, _WIN_LIBDIR and CMAKE_SYSTEM_PROCESSOR first.
set(CMAKE_SYSTEM_NAME Windows)

set(LLVM_BIN /opt/homebrew/opt/llvm/bin)
set(CMAKE_C_COMPILER ${LLVM_BIN}/clang-cl)
set(CMAKE_CXX_COMPILER ${LLVM_BIN}/clang-cl)
set(CMAKE_LINKER /opt/homebrew/opt/lld/bin/lld-link)
set(CMAKE_RC_COMPILER ${LLVM_BIN}/llvm-rc)
set(CMAKE_MT ${LLVM_BIN}/llvm-mt)

if(DEFINED ENV{XWIN_DIR})
  set(XWIN_DIR $ENV{XWIN_DIR})
else()
  set(XWIN_DIR $ENV{HOME}/.xwin)
endif()
if(NOT EXISTS ${XWIN_DIR}/crt/lib/${_WIN_LIBDIR})
  message(FATAL_ERROR "[PLG-XWIN] no xwin splat at ${XWIN_DIR}: run xwin --accept-license --arch x86,x86_64 --cache-dir ~/.xwin-cache splat --output ${XWIN_DIR}")
endif()

set(_includes
  /imsvc${XWIN_DIR}/crt/include
  /imsvc${XWIN_DIR}/sdk/include/ucrt
  /imsvc${XWIN_DIR}/sdk/include/um
  /imsvc${XWIN_DIR}/sdk/include/shared)
string(JOIN " " _includes ${_includes})
set(CMAKE_C_FLAGS_INIT "--target=${_WIN_TRIPLE} ${_includes}")
set(CMAKE_CXX_FLAGS_INIT "--target=${_WIN_TRIPLE} ${_includes}")

set(_libpaths
  /libpath:${XWIN_DIR}/crt/lib/${_WIN_LIBDIR}
  /libpath:${XWIN_DIR}/sdk/lib/um/${_WIN_LIBDIR}
  /libpath:${XWIN_DIR}/sdk/lib/ucrt/${_WIN_LIBDIR})
string(JOIN " " _libpaths ${_libpaths})
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_libpaths}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "${_libpaths}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_libpaths}")

# CMake's compiler check builds in Debug unless told otherwise, and there is no debug CRT.
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
