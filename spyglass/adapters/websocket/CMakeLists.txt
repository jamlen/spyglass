# WebSocket's protocol core: the server for the browser link (ADR 0014 rule 8) and phones (ADR 0024), and the client for TrackAudio's
# (ADR 0023). Bytes in, bytes out, no I/O.
add_library(spyglass_websocket STATIC src/client.cpp src/connection.cpp src/digest.cpp src/frames.cpp src/headers.cpp src/request.cpp)
target_include_directories(spyglass_websocket PUBLIC include)
target_link_libraries(spyglass_websocket PRIVATE spyglass_warnings)
