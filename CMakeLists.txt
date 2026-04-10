cmake_minimum_required(VERSION 3.16)
project(arc_cache_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(example_arc_demo examples/arc_demo.cpp)

target_include_directories(example_arc_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_unit_components tests/unit_components_test.cpp)
add_executable(test_integration_arc tests/integration_arc_test.cpp)
add_executable(test_concurrency_stress tests/concurrency_stress_test.cpp)

target_include_directories(test_unit_components PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(test_integration_arc PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(test_concurrency_stress PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
