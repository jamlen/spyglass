# The rest of the core (ADR 0008 rule 3): no OS, sim or network headers.
add_library(spyglass_session STATIC src/ownership.cpp src/runways.cpp src/saved_views.cpp src/session.cpp src/voices.cpp)
target_include_directories(spyglass_session PUBLIC include)
target_link_libraries(spyglass_session PUBLIC spyglass_rig PRIVATE spyglass_warnings)
