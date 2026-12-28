# A TCP listener on loopback over Winsock or BSD sockets, for the browser extension's link (ADR 0014).
add_library(spyglass_tcp STATIC src/listener.cpp)
target_include_directories(spyglass_tcp PUBLIC include)
target_link_libraries(spyglass_tcp PUBLIC spyglass_sockets PRIVATE spyglass_warnings)
