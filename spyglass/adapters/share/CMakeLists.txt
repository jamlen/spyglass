# Saved views as a zip file to share (ADR 0020): portable, tested on the host.
add_library(spyglass_share STATIC src/view_zip.cpp)
target_include_directories(spyglass_share PUBLIC include)
target_link_libraries(spyglass_share PUBLIC spyglass_protocol PRIVATE spyglass_link spyglass_miniz spyglass_warnings)
