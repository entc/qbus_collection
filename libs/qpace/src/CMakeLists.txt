INCLUDE_DIRECTORIES("../../cape/src")

#----------------------------------------------------------------------------------

SET(QPACE_SOURCES
  qpace.c
  qpace_item.c
)

SET(QPACE_HEADERS
  qpace.h
  qpace_item.h
)

#----------------------------------------------------------------------------------

add_library             (qpace STATIC ${QPACE_SOURCES} ${QPACE_HEADERS})
target_link_libraries   (qpace cape)

install (TARGETS qpace DESTINATION lib)

#----------------------------------------------------------------------------------
