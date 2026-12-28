# The WebSocket server's protocol core for the browser link (ADR 0014 rule 8): bytes in, bytes out, no I/O.
add_library(spyglass_websocket STATIC src/connection.cpp src/digest.cpp)
target_include_directories(spyglass_websocket PUBLIC include)
target_link_libraries(spyglass_websocket PRIVATE spyglass_warnings)
