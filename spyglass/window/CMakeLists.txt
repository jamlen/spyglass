# Spyglass's window (ADR 0021): the page in ui/, shown by the system's own web view. WebView2 on Windows and
# WKWebView on the Mac; Linux has none yet.
set(page "${CMAKE_CURRENT_SOURCE_DIR}/../../ui/index.html")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${page}")
file(READ "${page}" SPYGLASS_PAGE)
configure_file(src/page.h.in page.h @ONLY)

if(WIN32)
  include(../../cmake/webview2.cmake)
  spyglass_webview2(webview2)
  add_library(spyglass_window STATIC src/window_windows.cpp)
  target_include_directories(spyglass_window SYSTEM PRIVATE "${webview2}/include")
  # The one Windows SDK header that WebView2.h needs from the WinRT folder, which the toolchain leaves out.
  target_include_directories(spyglass_window PRIVATE src/webview2)
  target_compile_definitions(spyglass_window PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(spyglass_window PRIVATE "${webview2}/x64/WebView2LoaderStatic.lib"
    advapi32 ole32 psapi shell32 shlwapi user32 version)
elseif(APPLE)
  add_library(spyglass_window STATIC src/window_mac.mm)
  target_compile_options(spyglass_window PRIVATE -fobjc-arc)
  target_link_libraries(spyglass_window PRIVATE "-framework Cocoa" "-framework WebKit")
else()
  add_library(spyglass_window STATIC src/no_window.cpp)
endif()
target_include_directories(spyglass_window PUBLIC include PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(spyglass_window PRIVATE spyglass_warnings)
