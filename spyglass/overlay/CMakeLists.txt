# The label's window over the sim (ADR 0015): Windows only, part of spyglass.exe. label/ decides what it
# shows and where.
if(WIN32)
  # What draws a label, for the windows and for the X-Plane plugin.
  add_library(spyglass_draw STATIC src/draw.cpp)
  target_include_directories(spyglass_draw PUBLIC include)
  target_link_libraries(spyglass_draw PUBLIC spyglass_label gdiplus PRIVATE spyglass_warnings)
  target_compile_definitions(spyglass_draw PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)

  add_library(spyglass_overlay STATIC src/overlay.cpp)
  target_include_directories(spyglass_overlay PUBLIC include)
  target_link_libraries(spyglass_overlay PUBLIC spyglass_label spyglass_sim spyglass_spdlog
    PRIVATE spyglass_warnings spyglass_draw gdi32 user32)
else()
  # The same class, showing nothing.
  add_library(spyglass_overlay STATIC src/no_overlay.cpp)
  target_include_directories(spyglass_overlay PUBLIC include)
  target_link_libraries(spyglass_overlay PUBLIC spyglass_label spyglass_sim spyglass_spdlog PRIVATE spyglass_warnings)
endif()
