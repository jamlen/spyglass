# The report both sims give the app's controller, and what both use to make it.
add_library(spyglass_sim STATIC src/report.cpp src/keys.cpp src/neighbours.cpp)
target_include_directories(spyglass_sim PUBLIC include)
target_link_libraries(spyglass_sim PUBLIC spyglass_protocol spyglass_rig PRIVATE spyglass_warnings)
