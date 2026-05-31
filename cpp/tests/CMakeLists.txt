cmake_minimum_required(VERSION 3.24)

set(TEST_SOURCES
    graph_test.cpp
    routing_test.cpp
    event_engine_test.cpp
    simulation_test.cpp
)

add_executable(sim_tests ${TEST_SOURCES})

target_link_libraries(sim_tests
    PRIVATE
        sim_core
        GTest::gtest_main
)

if(NOT MSVC)
    target_compile_options(sim_tests PRIVATE -Wno-missing-field-initializers)
endif()

include(GoogleTest)
gtest_discover_tests(sim_tests)
