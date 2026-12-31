# Spyglass's window (ADR 0021): the page in ui/, shown by the system's own web view. WebView2 on Windows and
# WKWebView on the Mac; Linux has none yet. Phones and tablets are served the same page (ADR 0024).
set(ui "${CMAKE_CURRENT_SOURCE_DIR}/../../ui")
find_program(SPYGLASS_NPM npm REQUIRED NO_CMAKE_FIND_ROOT_PATH)
file(GLOB page_sources CONFIGURE_DEPENDS "${ui}/src/*")
# The builds share ui/, and each makes its own page.h.
add_custom_command(
  OUTPUT "${ui}/node_modules/.package-lock.json"
  COMMAND "${SPYGLASS_NPM}" ci --no-audit --no-fund --silent
  DEPENDS "${ui}/package-lock.json"
  WORKING_DIRECTORY "${ui}"
  COMMENT "Getting what builds the window's page")
add_custom_command(
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/page/spyglass/page.h"
  COMMAND "${SPYGLASS_NPM}" run --silent build -- "${CMAKE_CURRENT_BINARY_DIR}/page/spyglass/page.h"
  DEPENDS ${page_sources} "${ui}/build.mjs" "${ui}/node_modules/.package-lock.json"
    "${ui}/../protocol/generated/ui/messages.ts"
    "${ui}/../site/static/fonts/overpass.woff2" "${ui}/../site/static/fonts/overpass-mono.woff2"
  WORKING_DIRECTORY "${ui}"
  COMMENT "Building the window's page")
set(page "${CMAKE_CURRENT_BINARY_DIR}/page/spyglass/page.h")
add_custom_target(spyglass_page_header DEPENDS "${page}")
add_library(spyglass_page INTERFACE)
add_dependencies(spyglass_page spyglass_page_header)
target_include_directories(spyglass_page INTERFACE ${CMAKE_CURRENT_BINARY_DIR}/page)

if(WIN32)
  include(../../cmake/webview2.cmake)
  spyglass_webview2(webview2)
  add_library(spyglass_window STATIC src/window_windows.cpp)
  target_include_directories(spyglass_window SYSTEM PRIVATE "${webview2}/include")
  # The one Windows SDK header that WebView2.h needs from the WinRT folder, which the toolchain leaves out.
  target_include_directories(spyglass_window PRIVATE src/webview2)
  target_compile_definitions(spyglass_window PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(spyglass_window PRIVATE "${webview2}/x64/WebView2LoaderStatic.lib"
    advapi32 dwmapi ole32 psapi shell32 shlwapi user32 version)
elseif(APPLE)
  add_library(spyglass_window STATIC src/window_mac.mm)
  target_compile_options(spyglass_window PRIVATE -fobjc-arc)
  target_link_libraries(spyglass_window PRIVATE "-framework Cocoa" "-framework WebKit")
else()
  add_library(spyglass_window STATIC src/no_window.cpp)
endif()
target_include_directories(spyglass_window PUBLIC include)
target_link_libraries(spyglass_window PRIVATE spyglass_page spyglass_warnings)
