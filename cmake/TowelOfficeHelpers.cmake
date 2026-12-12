# Shared CMake helpers for TowelOffice.
#
# On Windows the Rust FFI is a DLL, and Windows does not have an rpath. Copy the
# DLL next to each executable after linking so the apps (and ctest) can start
# directly from the build tree without any PATH tweaks or manual copying.

function(toweloffice_deploy_ffi target)
  if(NOT WIN32)
    return()
  endif()
  if(NOT TARGET toweloffice_ffi)
    return()
  endif()
  if(NOT TARGET ${target})
    message(FATAL_ERROR "toweloffice_deploy_ffi: unknown target '${target}'")
  endif()

  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "$<TARGET_FILE:toweloffice_ffi>"
      "$<TARGET_FILE_DIR:${target}>"
    COMMENT "Deploying toweloffice_ffi runtime next to ${target}"
    VERBATIM)
endfunction()
