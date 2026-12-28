# Flight plans from VATSIM's public data (ADR 0015): what to look up and when is portable and tested on the
# host; the download is Windows only and part of spyglass.exe.
add_library(spyglass_vatsim STATIC src/plans.cpp)
target_include_directories(spyglass_vatsim PUBLIC include)
target_link_libraries(spyglass_vatsim PRIVATE spyglass_rig spyglass_json spyglass_warnings)

if(WIN32)
  add_library(spyglass_vatsim_download STATIC src/download.cpp)
  target_link_libraries(spyglass_vatsim_download PUBLIC spyglass_vatsim PRIVATE spyglass_warnings winhttp)
  target_compile_definitions(spyglass_vatsim_download PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
else()
  # The same class, which has nothing to download for while the label is Windows only.
  add_library(spyglass_vatsim_download STATIC src/no_download.cpp)
  target_link_libraries(spyglass_vatsim_download PUBLIC spyglass_vatsim PRIVATE spyglass_warnings)
endif()
