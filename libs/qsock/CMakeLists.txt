add_subdirectory (src)
add_subdirectory (app)

# for docker install
INSTALL (DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src DESTINATION ${CMAKE_BINARY_DIR}/docker/qbus_collection/libs/qsock)

if(BUILD_TESTING AND TARGET unity)

  add_subdirectory (test)

endif()
