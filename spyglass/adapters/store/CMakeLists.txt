# What the app keeps between runs: portable, tested on the host.
add_library(spyglass_store STATIC src/view_file.cpp src/setting_file.cpp)
target_include_directories(spyglass_store PUBLIC include)
target_link_libraries(spyglass_store PUBLIC spyglass_protocol PRIVATE spyglass_link spyglass_warnings)
