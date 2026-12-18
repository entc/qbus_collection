INCLUDE_DIRECTORIES("../src" "../../cape/src")

add_executable(qpace_tests
    qpace_test.c
    qpace_test_scheduler.c
    qpace_test_frequencies.c
    qpace_test_queue.c
)

target_link_libraries(qpace_tests PRIVATE qpace unity)

add_test(NAME qpace_tests COMMAND qpace_tests)
