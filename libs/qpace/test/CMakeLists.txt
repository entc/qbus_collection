INCLUDE_DIRECTORIES("../src" "../../cape/src")

#----------------------------------------------------------------------------------

add_executable(qpace_tests
    qpace_test.c
    qpace_test_scheduler.c
    qpace_test_frequencies.c
    qpace_test_queue.c
)

target_link_libraries(qpace_tests PRIVATE qpace unity)

add_test(NAME qpace_tests COMMAND qpace_tests)

#----------------------------------------------------------------------------------

add_executable(qpace_test_blocks
    qpace_test_blocks.c
)

target_link_libraries(qpace_test_blocks PRIVATE qpace unity)

add_test(NAME qpace_test_blocks COMMAND qpace_test_blocks)

#----------------------------------------------------------------------------------

add_executable(qpace_test_blocks_stress
    qpace_test_blocks_stress.c
)

target_link_libraries(qpace_test_blocks_stress PRIVATE qpace unity)

add_test(NAME qpace_test_blocks_stress COMMAND qpace_test_blocks_stress)

#----------------------------------------------------------------------------------

add_executable(qpace_test_blocks_scheduler
    qpace_test_blocks_scheduler.c
)

target_link_libraries(qpace_test_blocks_scheduler PRIVATE qpace unity)

add_test(NAME qpace_test_blocks_scheduler COMMAND qpace_test_blocks_scheduler)

#----------------------------------------------------------------------------------
