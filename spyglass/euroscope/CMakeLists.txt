# The EuroScope plugin's logic: portable, tested on the host. The DLL itself is euroscope/plugin/, built
# only for 32-bit Windows, as EuroScope is.
add_library(spyglass_euroscope_core STATIC core/src/plugin_core.cpp)
target_include_directories(spyglass_euroscope_core PUBLIC core/include)
target_link_libraries(spyglass_euroscope_core PUBLIC spyglass_console spyglass_protocol PRIVATE spyglass_rig spyglass_session spyglass_warnings)

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
  add_subdirectory(plugin)
endif()
