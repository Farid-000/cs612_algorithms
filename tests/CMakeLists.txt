add_executable(test_correctness test_correctness.cpp)
target_link_libraries(test_correctness PRIVATE routeopt_lib)
add_test(NAME test_correctness COMMAND test_correctness)

add_executable(test_edge_cases test_edge_cases.cpp)
target_link_libraries(test_edge_cases PRIVATE routeopt_lib)
add_test(NAME test_edge_cases COMMAND test_edge_cases)

add_executable(test_algorithms test_algorithms.cpp)
target_link_libraries(test_algorithms PRIVATE routeopt_lib)
add_test(NAME test_algorithms COMMAND test_algorithms)

add_executable(test_generator test_generator.cpp)
target_link_libraries(test_generator PRIVATE routeopt_lib)
add_test(NAME test_generator COMMAND test_generator)

add_executable(test_smoke test_smoke.cpp)
target_link_libraries(test_smoke PRIVATE routeopt_lib)
add_test(NAME test_smoke COMMAND test_smoke)
