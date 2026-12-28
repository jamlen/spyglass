# MSFS's side of the app: the core is portable and tested on the host; the SimConnect adapter is
# Windows only and part of spyglass.exe.
add_library(spyglass_msfs_core STATIC core/src/msfs_core.cpp core/src/label_panel.cpp)
target_include_directories(spyglass_msfs_core PUBLIC core/include)
target_link_libraries(spyglass_msfs_core PUBLIC spyglass_rig spyglass_protocol spyglass_session spyglass_sim spyglass_label PRIVATE spyglass_json spyglass_warnings)

# The connection to MSFS, under the LGPL (client/README.md): a DLL of its own, so that anyone can replace it.
# Off Windows only the host tests use it, over a transport of their own.
if(WIN32)
  add_library(spyglass_msfs_client SHARED client/src/connection.cpp client/src/packets.cpp client/src/pipe_windows.cpp)
  set_target_properties(spyglass_msfs_client PROPERTIES OUTPUT_NAME spyglass-msfs PREFIX "")
  spyglass_version_info(spyglass_msfs_client DESCRIPTION "Spyglass's connection to MSFS (LGPL-3.0)")
  target_compile_definitions(spyglass_msfs_client PRIVATE SPYGLASS_MSFS_CLIENT_BUILD WIN32_LEAN_AND_MEAN NOMINMAX)
elseif(SPYGLASS_TESTS)
  add_library(spyglass_msfs_client STATIC client/src/connection.cpp client/src/packets.cpp client/src/no_pipe.cpp)
endif()
if(TARGET spyglass_msfs_client)
  target_include_directories(spyglass_msfs_client PUBLIC client/include)
  target_link_libraries(spyglass_msfs_client PRIVATE spyglass_warnings)
endif()

if(WIN32)
  add_library(spyglass_simconnect STATIC simconnect/src/simconnect_link.cpp)
  target_include_directories(spyglass_simconnect PUBLIC simconnect/include)
  target_link_libraries(spyglass_simconnect
    PUBLIC spyglass_msfs_core spyglass_spdlog
    PRIVATE spyglass_warnings spyglass_msfs_client)
  target_compile_definitions(spyglass_simconnect PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  # Delay-loaded, so a missing DLL is a logged error and X-Plane still works.
  target_link_libraries(spyglass_simconnect PUBLIC delayimp)
  target_link_options(spyglass_simconnect INTERFACE /DELAYLOAD:spyglass-msfs.dll)
else()
  # MSFS only runs on Windows: the same class, never connected.
  add_library(spyglass_simconnect STATIC simconnect/src/no_simconnect.cpp)
  target_include_directories(spyglass_simconnect PUBLIC simconnect/include)
  target_link_libraries(spyglass_simconnect PUBLIC spyglass_msfs_core spyglass_spdlog PRIVATE spyglass_warnings)
endif()
