# What TrackAudio says of who is transmitting (ADR 0023).
add_library(spyglass_trackaudio STATIC src/message.cpp)
target_include_directories(spyglass_trackaudio PUBLIC include)
target_link_libraries(spyglass_trackaudio PUBLIC spyglass_session PRIVATE spyglass_json spyglass_warnings)
