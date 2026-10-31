# Unit tests (GoogleTest) and the benchmark executable. Included from backend/CMakeLists.txt.
add_executable(visa_tests
  test_sorting.cpp test_searching.cpp test_text.cpp test_graph.cpp)
target_include_directories(visa_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(visa_tests PRIVATE GTest::gtest GTest::gtest_main)
add_test(NAME algorithms COMMAND visa_tests)

add_executable(visa_benchmark ${CMAKE_SOURCE_DIR}/src/algorithms/benchmark.cpp)
target_include_directories(visa_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src)

if(MSVC)
  target_compile_options(visa_tests PRIVATE /utf-8)
  target_compile_options(visa_benchmark PRIVATE /utf-8)
endif()
