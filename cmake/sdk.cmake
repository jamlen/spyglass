# Finds an SDK whose files can't be committed (ADR 0017). <var> is set to the folder named by the
# environment variable <env>, or to <default> in the home folder, once it holds every file listed.
#
#   spyglass_sdk(<var> <env> <default> <file>...)
function(spyglass_sdk var env default)
  if(DEFINED ENV{${env}})
    file(TO_CMAKE_PATH "$ENV{${env}}" dir)
  else()
    file(TO_CMAKE_PATH "$ENV{HOME}/${default}" dir)
  endif()
  foreach(file IN LISTS ARGN)
    if(NOT EXISTS "${dir}/${file}")
      message(FATAL_ERROR "[SDK-MISSING] no ${file} in ${dir}: README.md, \"SDK files\", says where to get it, or set ${env} to its folder")
    endif()
  endforeach()
  set(${var} "${dir}" PARENT_SCOPE)
endfunction()
