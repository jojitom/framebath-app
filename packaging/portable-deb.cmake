# Runs after CPack has built the .deb.
# Ubuntu 24.04 calls the Qt libraries libqt6gui6t64 and so on; later versions call most of them libqt6gui6.
# dpkg-shlibdeps only writes the names of the version we build on, so accept either name.
foreach(deb IN LISTS CPACK_PACKAGE_FILES)
  if(NOT deb MATCHES "\\.deb$")
    continue()
  endif()
  set(tree "${deb}.tree")
  file(REMOVE_RECURSE "${tree}")
  execute_process(COMMAND dpkg-deb --raw-extract "${deb}" "${tree}" COMMAND_ERROR_IS_FATAL ANY)
  file(READ "${tree}/DEBIAN/control" control)
  string(REGEX REPLACE "(libqt6[a-z]+6)t64( \\([^)]*\\))?" "\\1t64\\2 | \\1\\2" control "${control}")
  file(WRITE "${tree}/DEBIAN/control" "${control}")
  execute_process(COMMAND dpkg-deb --root-owner-group --build "${tree}" "${deb}" COMMAND_ERROR_IS_FATAL ANY)
  file(REMOVE_RECURSE "${tree}")
endforeach()
