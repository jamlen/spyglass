# Loopback UDP over Winsock or BSD sockets, for the app and the X-Plane plugin.
add_library(spyglass_udp STATIC src/loopback.cpp)
target_include_directories(spyglass_udp PUBLIC include)
target_link_libraries(spyglass_udp PUBLIC spyglass_sockets PRIVATE spyglass_warnings)
