# The X-Plane plugin's logic: portable, tested on the host. The .xpl itself is xplane/plugin/.
add_library(spyglass_xplane_core STATIC core/src/plugin_core.cpp)
target_include_directories(spyglass_xplane_core PUBLIC core/include)
target_link_libraries(spyglass_xplane_core PUBLIC spyglass_rig spyglass_protocol spyglass_sim spyglass_label PRIVATE spyglass_warnings)

add_subdirectory(plugin)
