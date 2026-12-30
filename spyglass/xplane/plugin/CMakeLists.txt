# The .xpl. X-Plane loads <folder>/{win_x64,mac_x64,lin_x64}/<name>.xpl; the Mac one is universal.
set(_sdk ${CMAKE_CURRENT_SOURCE_DIR}/../sdk)
add_library(spyglass_xpl MODULE plugin.cpp $<IF:$<BOOL:${WIN32}>,label_drawer.cpp,no_label_drawer.cpp>)
set_target_properties(spyglass_xpl PROPERTIES OUTPUT_NAME Spyglass SUFFIX .xpl PREFIX "")
spyglass_version_info(spyglass_xpl DESCRIPTION "Spyglass X-Plane plugin")
target_include_directories(spyglass_xpl SYSTEM PRIVATE ${_sdk}/CHeaders/XPLM)
target_compile_definitions(spyglass_xpl PRIVATE
  IBM=$<BOOL:${WIN32}> APL=$<BOOL:${APPLE}> LIN=$<NOT:$<OR:$<BOOL:${WIN32}>,$<BOOL:${APPLE}>>>
  XPLM200 XPLM210 XPLM300 XPLM301 XPLM302 XPLM303 XPLM400 XPLM410 XPLM420 XPLM430)
target_link_libraries(spyglass_xpl PRIVATE spyglass_xplane_core spyglass_link spyglass_udp spyglass_warnings)
if(WIN32)
  target_compile_definitions(spyglass_xpl PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(spyglass_xpl PRIVATE ${_sdk}/Libraries/Win/XPLM_64.lib spyglass_draw opengl32)
elseif(APPLE)
  # X-Plane has the XPLM functions; they are found when it loads the plugin.
  target_link_options(spyglass_xpl PRIVATE -undefined dynamic_lookup)
else()
  # As on the Mac. Only the plugin's entry points are visible, so nothing clashes with X-Plane's own.
  target_link_options(spyglass_xpl PRIVATE -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/exports.map)
  set_target_properties(spyglass_xpl PROPERTIES LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/exports.map)
endif()
