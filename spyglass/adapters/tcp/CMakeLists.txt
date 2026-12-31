# TCP over Winsock or BSD sockets: a listener for the browser extension's link (ADR 0014) and phones (ADR 0024), and a
# connector for TrackAudio's (ADR 0023).
add_library(spyglass_tcp STATIC src/connector.cpp src/listener.cpp)
target_include_directories(spyglass_tcp PUBLIC include)
target_link_libraries(spyglass_tcp PUBLIC spyglass_sockets PRIVATE spyglass_warnings)
