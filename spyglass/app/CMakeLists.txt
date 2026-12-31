# The app's core: portable, tested on the host. The executable is added below.
add_library(spyglass_app_core STATIC src/controller.cpp src/arguments.cpp src/euroscope_watch.cpp src/share_views.cpp src/ui_link.cpp src/pairing.cpp src/phone_server.cpp)
target_include_directories(spyglass_app_core PUBLIC include)
target_link_libraries(spyglass_app_core PUBLIC spyglass_label spyglass_vatsim spyglass_session spyglass_sim spyglass_console spyglass_protocol spyglass_tcp spyglass_websocket Threads::Threads PRIVATE spyglass_link spyglass_share spyglass_warnings)
# PUBLIC so the tests can check `versionText()` against it.
target_compile_definitions(spyglass_app_core PUBLIC SPYGLASS_VERSION="${PROJECT_VERSION}")

add_executable(spyglass src/main.cpp src/web_socket_server.cpp src/process.cpp src/stop_request.cpp)
spyglass_version_info(spyglass DESCRIPTION "Spyglass: points the sim's camera at an aircraft")
target_link_libraries(spyglass PRIVATE spyglass_app_core spyglass_link spyglass_store spyglass_udp spyglass_tcp spyglass_websocket spyglass_websocket_link spyglass_trackaudio spyglass_chaseplane spyglass_simconnect spyglass_overlay spyglass_window spyglass_page spyglass_vatsim_download spyglass_spdlog spyglass_warnings Threads::Threads)
if(WIN32)
  target_sources(spyglass PRIVATE src/icon.rc)
  target_link_libraries(spyglass PRIVATE winmm shell32 ole32)
  target_compile_definitions(spyglass PRIVATE _CRT_SECURE_NO_WARNINGS)
  add_custom_command(TARGET spyglass POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:spyglass_msfs_client> $<TARGET_FILE_DIR:spyglass>)
endif()
