# The per-frame core (ADR 0008 rule 2): no OS, sim or network headers.
add_library(spyglass_rig STATIC src/callsign.cpp src/geo.cpp src/rig.cpp src/wingspans.cpp)
target_include_directories(spyglass_rig PUBLIC include)
target_link_libraries(spyglass_rig PRIVATE spyglass_warnings)
