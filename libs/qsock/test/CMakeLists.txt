INCLUDE_DIRECTORIES("../src" "../../cape/src")

#-----------------------------------------------------------------------------

add_executable(qsock_tests
    qsock_test.c
)

target_link_libraries(qsock_tests PRIVATE qsock unity)

add_test(NAME qsock_tests COMMAND qsock_tests)

#-----------------------------------------------------------------------------

add_executable(qsock_tests_aio
    qsock_test_aio.c
)

target_link_libraries(qsock_tests_aio PRIVATE qsock unity)

add_test(NAME qsock_tests_aio COMMAND qsock_tests_aio)

#-----------------------------------------------------------------------------
