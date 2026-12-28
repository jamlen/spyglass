# What Winsock and BSD sockets do differently, for the udp and tcp adapters. Headers only.
add_library(spyglass_sockets INTERFACE)
target_include_directories(spyglass_sockets INTERFACE include)
if(WIN32)
  target_compile_definitions(spyglass_sockets INTERFACE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(spyglass_sockets INTERFACE ws2_32)
endif()
