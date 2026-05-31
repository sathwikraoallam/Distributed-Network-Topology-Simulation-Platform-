cmake_minimum_required(VERSION 3.24)

# ── Protobuf code generation ──────────────────────────────────────────────────
find_package(Protobuf CONFIG REQUIRED)

set(PROTO_FILE "${CMAKE_SOURCE_DIR}/proto/simulation.proto")
set(PROTO_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY ${PROTO_OUT_DIR})

set(PROTO_SRCS "${PROTO_OUT_DIR}/simulation.pb.cc")
set(PROTO_HDRS "${PROTO_OUT_DIR}/simulation.pb.h")

add_custom_command(
    OUTPUT ${PROTO_SRCS} ${PROTO_HDRS}
    COMMAND protobuf::protoc
        --proto_path=${CMAKE_SOURCE_DIR}/proto
        --cpp_out=${PROTO_OUT_DIR}
        ${PROTO_FILE}
    DEPENDS ${PROTO_FILE}
    COMMENT "Generating protobuf sources"
)

# ── sim_core library ─────────────────────────────────────────────────────────
find_package(spdlog CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(yaml-cpp CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(httplib CONFIG REQUIRED)

set(SIM_SOURCES
    src/core/clock.cpp
    src/core/config.cpp
    src/core/simulation.cpp
    src/graph/graph.cpp
    src/graph/topology_loader.cpp
    src/graph/topology_generator.cpp
    src/routing/algorithms.cpp
    src/events/event_queue.cpp
    src/events/event_engine.cpp
    src/events/replay.cpp
    src/resources/resource_manager.cpp
    src/metrics/metrics_registry.cpp
    src/api/rest_server.cpp
    ${PROTO_SRCS}
)

add_library(sim_core STATIC ${SIM_SOURCES})

target_include_directories(sim_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${PROTO_OUT_DIR}
)

target_link_libraries(sim_core
    PUBLIC
        spdlog::spdlog
        fmt::fmt
        yaml-cpp::yaml-cpp
        nlohmann_json::nlohmann_json
        httplib::httplib
        protobuf::libprotobuf
)

target_compile_features(sim_core PUBLIC cxx_std_23)

# ── sim_server executable ────────────────────────────────────────────────────
add_executable(sim_server src/main.cpp)
target_link_libraries(sim_server PRIVATE sim_core)

# ── Tests ────────────────────────────────────────────────────────────────────
if(SIM_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_subdirectory(tests)
    if(SIM_ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug")
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
            target_compile_options(sim_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(sim_tests PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endif()

# ── Benchmarks ───────────────────────────────────────────────────────────────
if(SIM_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
