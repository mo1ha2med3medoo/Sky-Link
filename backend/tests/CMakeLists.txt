# Unit tests (GoogleTest) and the benchmark executable. Included from backend/CMakeLists.txt.
add_executable(visa_tests
  test_sorting.cpp test_searching.cpp test_text.cpp test_graph.cpp
  test_security.cpp test_workflow.cpp test_admin.cpp test_booking_concurrency.cpp test_payment_flow.cpp
  test_admin_flow.cpp test_ai.cpp test_chat_flow.cpp test_support.cpp test_support_flow.cpp)
target_include_directories(visa_tests PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(visa_tests PRIVATE visa_core GTest::gtest GTest::gtest_main)
add_test(NAME all COMMAND visa_tests)

add_executable(visa_benchmark ${CMAKE_SOURCE_DIR}/src/algorithms/benchmark.cpp)
target_include_directories(visa_benchmark PRIVATE ${CMAKE_SOURCE_DIR}/src)

add_executable(visa_dbdiag db_diag.cpp)
target_link_libraries(visa_dbdiag PRIVATE visa_core)

if(MSVC)
  target_compile_options(visa_tests PRIVATE /utf-8)
  target_compile_options(visa_benchmark PRIVATE /utf-8)
endif()
