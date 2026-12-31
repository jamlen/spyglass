# Who is transmitting, from TrackAudio's WebSocket on this PC (ADR 0023).
add_library(spyglass_trackaudio STATIC src/link.cpp src/message.cpp)
target_include_directories(spyglass_trackaudio PUBLIC include)
target_link_libraries(spyglass_trackaudio PUBLIC spyglass_session spyglass_tcp spyglass_websocket PRIVATE spyglass_json spyglass_warnings)
