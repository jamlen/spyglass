add_executable(spyglass_tests main.cpp rig/callsign_tests.cpp rig/geo_tests.cpp rig/rig_tests.cpp rig/wingspans_tests.cpp session/session_tests.cpp session/voices_tests.cpp session/saved_views_tests.cpp session/session_rig_tests.cpp session/ownership_tests.cpp
  link/link_tests.cpp
  console/parse_tests.cpp
  label/glide_tests.cpp
  label/label_tests.cpp
  label/radar_tests.cpp
  store/setting_file_tests.cpp
  store/view_file_tests.cpp
  share/view_zip_tests.cpp
  vatsim/plans_tests.cpp
  app/controller_tests.cpp
  app/euroscope_tests.cpp
  app/euroscope_watch_tests.cpp
  app/browser_tests.cpp
  app/deck_tests.cpp
  app/voice_tests.cpp
  app/arguments_tests.cpp
  app/loop_gaps_tests.cpp
  app/share_views_tests.cpp
  app/ui_tests.cpp
  app/pairing_tests.cpp
  app/phone_server_tests.cpp
  app/window_switch_tests.cpp
  udp/loopback_tests.cpp
  tcp/connector_tests.cpp
  tcp/listener_tests.cpp
  chaseplane/switch_tests.cpp
  trackaudio/message_tests.cpp
  websocket/client_tests.cpp
  websocket/link_tests.cpp
  websocket/connection_tests.cpp
  xplane/plugin_core_tests.cpp
  euroscope/plugin_core_tests.cpp
  sim/neighbours_tests.cpp
  sim/wire_view_tests.cpp
  sim/keys_tests.cpp
  msfs/client_tests.cpp
  msfs/msfs_core_tests.cpp
  msfs/label_panel_tests.cpp)
target_include_directories(spyglass_tests SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party)
target_link_libraries(spyglass_tests PRIVATE spyglass_session spyglass_link spyglass_app_core spyglass_xplane_core spyglass_euroscope_core spyglass_msfs_core spyglass_msfs_client spyglass_console spyglass_store spyglass_share spyglass_miniz spyglass_udp spyglass_tcp spyglass_websocket spyglass_websocket_link spyglass_trackaudio spyglass_chaseplane spyglass_label spyglass_sim spyglass_rig spyglass_warnings)
# The client's own headers, to give it a transport.
target_include_directories(spyglass_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../msfs/client/src)
add_test(NAME spyglass_tests COMMAND spyglass_tests)
