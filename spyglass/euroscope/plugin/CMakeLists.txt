# The EuroScope plugin DLL: 32-bit Windows only, as EuroScope is (ADR 0013 rule 7).
spyglass_sdk(_sdk EUROSCOPE_SDK_DIR .euroscope-sdk EuroScopePlugIn.h EuroScopePlugInDll.lib)
add_library(spyglass_euroscope SHARED plugin.cpp start_app.cpp)
set_target_properties(spyglass_euroscope PROPERTIES OUTPUT_NAME Spyglass PREFIX "")
spyglass_version_info(spyglass_euroscope DESCRIPTION "Spyglass EuroScope plugin")
# EuroScope's Plug-ins dialog shows the author and copyright as ANSI (Windows-1252) text, where © is
# byte 0xA9: octal, as a hex escape would run on into a following digit.
string(REPLACE "©" "\\251" _copyright_ansi "${SPYGLASS_COPYRIGHT}")
target_include_directories(spyglass_euroscope SYSTEM PRIVATE ${_sdk})
target_compile_definitions(spyglass_euroscope PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS
  SPYGLASS_VERSION="${PROJECT_VERSION}" SPYGLASS_AUTHOR="${SPYGLASS_AUTHOR}"
  SPYGLASS_COPYRIGHT_ANSI="${_copyright_ansi}")
if(DEFINED ENV{GITHUB_ACTIONS})
  # Errors there are public, and mustn't quote the SDK's header (ADR 0019).
  target_compile_options(spyglass_euroscope PRIVATE /clang:-fno-caret-diagnostics)
endif()
target_link_libraries(spyglass_euroscope PRIVATE spyglass_euroscope_core spyglass_link spyglass_warnings
  ${_sdk}/EuroScopePlugInDll.lib ws2_32 user32 gdi32 advapi32)
