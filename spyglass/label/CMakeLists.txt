# What the label on the followed aircraft says and where it goes (ADR 0015): portable, tested on the host.
add_library(spyglass_label STATIC src/glide.cpp src/label.cpp src/look.cpp src/names.cpp src/radar.cpp src/sun.cpp)
target_include_directories(spyglass_label PUBLIC include)
target_link_libraries(spyglass_label PRIVATE spyglass_warnings)
