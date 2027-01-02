# Turns ChasePlane off while Spyglass has MSFS's camera (ADR 0025). Messages in, messages out, no I/O.
add_library(spyglass_chaseplane STATIC src/switch.cpp)
target_include_directories(spyglass_chaseplane PUBLIC include)
target_link_libraries(spyglass_chaseplane PRIVATE spyglass_json spyglass_warnings)
