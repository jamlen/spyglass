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
