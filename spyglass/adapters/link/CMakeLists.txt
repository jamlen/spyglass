# The intent link's boundary (ADR 0011): portable, so the app and the X-Plane plugin share it.
add_library(spyglass_link STATIC src/link.cpp)
target_include_directories(spyglass_link PUBLIC include)
target_link_libraries(spyglass_link PUBLIC spyglass_protocol PRIVATE spyglass_jsonschema spyglass_warnings)
