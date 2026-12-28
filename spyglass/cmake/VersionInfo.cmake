# Windows version resources: what Explorer's Details tab shows for each Spyglass binary.

# spyglass_version_info(<target> DESCRIPTION <text>)
#   Gives <target> a VERSIONINFO resource with Spyglass's version, author and copyright, and
#   <text> as its description. Nothing off Windows.
function(spyglass_version_info target)
  if(NOT WIN32)
    return()
  endif()
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "DESCRIPTION" "")
  if(NOT arg_DESCRIPTION)
    message(FATAL_ERROR "spyglass_version_info(${target}) needs a DESCRIPTION")
  endif()
  get_target_property(type ${target} TYPE)
  if(type STREQUAL "EXECUTABLE")
    set(_type 0x1L) # VFT_APP
  elseif(type MATCHES "^(SHARED|MODULE)_LIBRARY$")
    set(_type 0x2L) # VFT_DLL
  else()
    message(FATAL_ERROR "spyglass_version_info(${target}): ${type} has no file version")
  endif()
  set(_description "${arg_DESCRIPTION}")
  # Read now, so call this after the target's OUTPUT_NAME and SUFFIX are set.
  get_target_property(name ${target} OUTPUT_NAME)
  if(NOT name)
    set(name ${target})
  endif()
  get_target_property(suffix ${target} SUFFIX)
  if(NOT suffix AND type STREQUAL "EXECUTABLE")
    set(suffix ${CMAKE_EXECUTABLE_SUFFIX})
  elseif(NOT suffix)
    set(suffix ${CMAKE_SHARED_LIBRARY_SUFFIX})
  endif()
  set(_file "${name}${suffix}")
  # llvm-rc reads only ASCII: the © goes in as a UTF-16 escape in a wide string.
  string(REPLACE "©" "\\x00A9" _copyright "${SPYGLASS_COPYRIGHT}")
  set(rc ${CMAKE_CURRENT_BINARY_DIR}/${target}-version.rc)
  configure_file(${PROJECT_SOURCE_DIR}/cmake/version-info.rc.in ${rc} @ONLY)
  target_sources(${target} PRIVATE ${rc})
endfunction()
