cmake_minimum_required(VERSION 3.10)
project(agri-robot-training VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

add_library(tractor_state_lib src/tractor_state.cpp)

add_executable(hello_cxx src/hello_cxx.cpp)
add_executable(test_tractor tests/test_tractor_state.cpp)
target_link_libraries(test_tractor tractor_state_lib)
add_executable(tcp_server src/tcp_server.cpp)
target_link_libraries(tcp_server tractor_state_lib)
add_executable(tcp_client src/tcp_client.cpp)
target_link_libraries(tcp_client tractor_state_lib)

add_executable(tcp_tractor_server src/tcp_tractor_server.cpp)
add_executable(tcp_tractor_client src/tcp_tractor_client.cpp)

add_executable(udp_telemetry_sender src/udp_telemetry_sender.cpp)
add_executable(udp_telemetry_receiver src/udp_telemetry_receiver.cpp)

# W3 Binary Protocol Library
add_library(agri_protocol_lib
    src/protocol.cpp
    src/sequence_tracker.cpp
)

target_include_directories(agri_protocol_lib
    PUBLIC ${PROJECT_SOURCE_DIR}/include
)

# W3 Protocol Unit Tests
enable_testing()

find_package(GTest REQUIRED)

add_executable(test_protocol
    tests/test_protocol.cpp
)

target_link_libraries(test_protocol
    PRIVATE
        agri_protocol_lib
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(test_protocol)

# W3 Payload Codec
target_sources(agri_protocol_lib
    PRIVATE src/protocol_payload.cpp
)

add_executable(test_protocol_payload
    tests/test_protocol_payload.cpp
)

target_link_libraries(test_protocol_payload
    PRIVATE
        agri_protocol_lib
        GTest::gtest_main
)

gtest_discover_tests(test_protocol_payload)


# W3 Sequence Tracker Tests
add_executable(test_sequence_tracker
    tests/test_sequence_tracker.cpp
)

target_link_libraries(test_sequence_tracker
    PRIVATE
        agri_protocol_lib
        GTest::gtest_main
)

gtest_discover_tests(test_sequence_tracker)
