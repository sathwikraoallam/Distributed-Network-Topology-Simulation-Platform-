cmake_minimum_required(VERSION 3.24)

find_package(Python COMPONENTS Interpreter Development REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(sim_engine bindings.cpp)

target_link_libraries(sim_engine PRIVATE sim_core)

target_compile_features(sim_engine PRIVATE cxx_std_23)

set_target_properties(sim_engine PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/python/bindings"
)
