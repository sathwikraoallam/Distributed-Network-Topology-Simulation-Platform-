cmake_minimum_required(VERSION 3.24)

project(distributed-network-sim
    VERSION 0.1.0
    DESCRIPTION "Distributed Network Topology Simulation Platform"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Warnings as errors
if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Sanitizers in Debug (tests only — avoid breaking Python .so load)
option(SIM_ENABLE_SANITIZERS "Enable ASan/UBSan for test targets in Debug" ON)

# vcpkg toolchain
if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "Vcpkg toolchain file")
endif()

option(SIM_BUILD_TESTS "Build unit tests" ON)
option(SIM_BUILD_BENCHMARKS "Build benchmarks" OFF)
option(SIM_BUILD_PYTHON "Build Python bindings" ON)

add_subdirectory(cpp)

if(SIM_BUILD_PYTHON)
    add_subdirectory(python/bindings)
endif()
