# WebView2's SDK (ADR 0021): the header and the static loader. At 14 MB it isn't committed. The first Windows
# build downloads Microsoft's NuGet package, checks its hash, and keeps it for the next.
#
#   spyglass_webview2(<var>)   sets <var> to the folder with include/ and x64/ in it
function(spyglass_webview2 var)
  set(version 1.0.4443.33)
  set(sha256 a570cb0767db31c525040c4f889aa32cedbd71ff92d5fc2e0e98b85f9530d44b)
  if(DEFINED ENV{WEBVIEW2_SDK_DIR})
    file(TO_CMAKE_PATH "$ENV{WEBVIEW2_SDK_DIR}" cache)
  else()
    file(TO_CMAKE_PATH "$ENV{HOME}/.webview2-sdk" cache)
  endif()
  set(package "${cache}/${version}.zip")
  set(dir "${cache}/${version}")
  set(hash "")
  if(EXISTS "${package}")
    file(SHA256 "${package}" hash)
  endif()
  if(NOT hash STREQUAL sha256)
    message(STATUS "Downloading the WebView2 SDK ${version} to ${cache}")
    file(DOWNLOAD
      https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/${version}/microsoft.web.webview2.${version}.nupkg
      "${package}" EXPECTED_HASH SHA256=${sha256} TLS_VERIFY ON STATUS status)
    list(GET status 0 failed)
    if(failed)
      message(FATAL_ERROR "[SDK-WEBVIEW2] can't download the WebView2 SDK: ${status}")
    endif()
    file(REMOVE_RECURSE "${dir}")
  endif()
  if(NOT EXISTS "${dir}/build/native/x64/WebView2LoaderStatic.lib")
    file(ARCHIVE_EXTRACT INPUT "${package}" DESTINATION "${dir}"
      PATTERNS build/native/include/* build/native/x64/*)
  endif()
  set(${var} "${dir}/build/native" PARENT_SCOPE)
endfunction()
