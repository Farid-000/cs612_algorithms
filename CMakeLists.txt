cmake_minimum_required(VERSION 3.16)
project(RouteOpt VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(ROUTEOPT_BUILD_TESTS "Build RouteOpt tests" ON)

set(ROUTEOPT_WARNING_FLAGS "-Wall -Wextra -Wpedantic -Wconversion -Wshadow")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${ROUTEOPT_WARNING_FLAGS}")

# Record flags without enabling -ffast-math. Numerical comparisons must remain IEEE-faithful.
string(TOUPPER "${CMAKE_BUILD_TYPE}" ROUTEOPT_BUILD_TYPE_UPPER)
set(ROUTEOPT_RECORDED_FLAGS "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${ROUTEOPT_BUILD_TYPE_UPPER}}")
string(STRIP "${ROUTEOPT_RECORDED_FLAGS}" ROUTEOPT_RECORDED_FLAGS)

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_SOURCE_DIR}/include/build_info.hpp.in"
    "${CMAKE_BINARY_DIR}/generated/build_info.hpp"
    @ONLY
)

add_library(routeopt_lib
    src/brute_force.cpp
    src/held_karp.cpp
    src/mst_double_tree.cpp
    src/nearest_neighbor.cpp
    src/generator.cpp
    src/benchmark.cpp
    src/matrix_io.cpp
    src/validation.cpp
    src/json_util.cpp
)
target_include_directories(routeopt_lib
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_BINARY_DIR}/generated
)
target_compile_features(routeopt_lib PUBLIC cxx_std_17)

add_executable(routeopt src/main.cpp)
target_link_libraries(routeopt PRIVATE routeopt_lib)

if(ROUTEOPT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
