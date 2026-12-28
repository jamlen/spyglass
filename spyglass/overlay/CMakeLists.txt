# The label's window over the sim (ADR 0015): Windows only, part of spyglass.exe. label/ decides what it
# shows and where.
if(WIN32)
  add_library(spyglass_overlay STATIC src/overlay.cpp src/draw.cpp)
  target_include_directories(spyglass_overlay PUBLIC include)
  target_link_libraries(spyglass_overlay PUBLIC spyglass_label spyglass_sim spyglass_spdlog
    PRIVATE spyglass_warnings gdiplus gdi32 user32)
  target_compile_definitions(spyglass_overlay PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
else()
  # The same class, showing nothing.
  add_library(spyglass_overlay STATIC src/no_overlay.cpp)
  target_include_directories(spyglass_overlay PUBLIC include)
  target_link_libraries(spyglass_overlay PUBLIC spyglass_label spyglass_sim spyglass_spdlog PRIVATE spyglass_warnings)
endif()
