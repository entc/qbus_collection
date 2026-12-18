add_subdirectory (src)

# for docker install
INSTALL (DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src DESTINATION ${CMAKE_BINARY_DIR}/docker/qbus_collection/libs/qpace)

if(BUILD_TESTING AND TARGET unity)

  add_subdirectory (test)

endif()
