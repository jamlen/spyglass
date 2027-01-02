cmake_minimum_required(VERSION 3.25)
project(Spyglass VERSION 0.3.0 LANGUAGES CXX)
find_package(Threads REQUIRED)

# Who Spyglass's binaries name as author and copyright holder (their Windows version resource).
set(SPYGLASS_AUTHOR "James Allen")
set(SPYGLASS_COPYRIGHT "© 2026 James Allen")
include(cmake/VersionInfo.cmake)
include(../cmake/sdk.cmake)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Static CRT, so the PC needs no Visual C++ runtime installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)

if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
endif()

option(SPYGLASS_TESTS "Build the host tests" ON)
option(SPYGLASS_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(spyglass_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(spyglass_warnings INTERFACE /W4 /WX)
else()
  target_compile_options(spyglass_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
endif()

if(SPYGLASS_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_subdirectory(third_party)
add_subdirectory(rig)
# The console parser, and so the EuroScope plugin, names saved views with the session's types.
add_subdirectory(session)
add_subdirectory(adapters/link)
add_subdirectory(adapters/console)
add_subdirectory(euroscope)

# EuroScope is 32-bit, so its plugin is built on its own for x86 (ADR 0013 rule 7); the rest is 64-bit.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  return()
endif()

add_subdirectory(sim)
add_subdirectory(adapters/store)
add_subdirectory(adapters/share)
add_subdirectory(adapters/vatsim)
add_subdirectory(adapters/sockets)
add_subdirectory(adapters/udp)
add_subdirectory(adapters/tcp)
add_subdirectory(adapters/websocket)
add_subdirectory(adapters/trackaudio)
add_subdirectory(adapters/chaseplane)
add_subdirectory(msfs)
add_subdirectory(label)
add_subdirectory(overlay)
add_subdirectory(window)
add_subdirectory(app)
add_subdirectory(xplane)

if(SPYGLASS_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
