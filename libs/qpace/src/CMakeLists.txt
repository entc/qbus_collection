INCLUDE_DIRECTORIES("../../cape/src")

#----------------------------------------------------------------------------------

SET(QPACE_SOURCES
  qpace.c
  qpace_item.c
  qpace_blocks.c
)

SET(QPACE_HEADERS
  qpace.h
  qpace_item.h
  qpace_blocks.h
)

#----------------------------------------------------------------------------------

add_library             (qpace STATIC ${QPACE_SOURCES} ${QPACE_HEADERS})
target_link_libraries   (qpace cape)

install (TARGETS qpace DESTINATION lib)

#----------------------------------------------------------------------------------
