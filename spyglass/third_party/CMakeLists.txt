# Vendored libraries (README.md), built without the project's warning flags.
add_library(spyglass_json INTERFACE)
target_include_directories(spyglass_json SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

set(_jsv ${CMAKE_CURRENT_SOURCE_DIR}/json-schema-validator/src)
add_library(spyglass_jsonschema STATIC
  ${_jsv}/json-validator.cpp ${_jsv}/json-uri.cpp ${_jsv}/json-patch.cpp
  ${_jsv}/json-schema-draft7.json.cpp ${_jsv}/string-format-check.cpp ${_jsv}/smtp-address-validator.cpp)
target_include_directories(spyglass_jsonschema SYSTEM PUBLIC ${_jsv})
target_link_libraries(spyglass_jsonschema PUBLIC spyglass_json)

add_library(spyglass_spdlog INTERFACE)
target_include_directories(spyglass_spdlog SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/spdlog/include)

# The generated protocol types (protocol/generate.sh).
add_library(spyglass_protocol INTERFACE)
target_include_directories(spyglass_protocol SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/../../protocol/generated)
target_link_libraries(spyglass_protocol INTERFACE spyglass_json)

# Built as C++, so the toolchains need no C compiler. Files are read and written by our own streams, which
# take any path on Windows, so without its stdio.
add_library(spyglass_miniz STATIC miniz/miniz.c)
set_source_files_properties(miniz/miniz.c PROPERTIES LANGUAGE CXX)
target_include_directories(spyglass_miniz SYSTEM PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/miniz)
target_compile_definitions(spyglass_miniz PUBLIC MINIZ_NO_STDIO MINIZ_NO_ZLIB_COMPATIBLE_NAMES PRIVATE _CRT_SECURE_NO_WARNINGS)
