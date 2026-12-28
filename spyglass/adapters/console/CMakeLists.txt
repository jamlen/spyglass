# The console's line parser (ADR 0007 rule 6): portable, tested on the host.
add_library(spyglass_console STATIC src/parse.cpp)
target_include_directories(spyglass_console PUBLIC include)
target_link_libraries(spyglass_console PUBLIC spyglass_rig spyglass_session PRIVATE spyglass_warnings)
