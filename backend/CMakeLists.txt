cmake_minimum_required(VERSION 3.21)
project(visa_booking_api LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Crow CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(CURL REQUIRED)
find_package(nanodbc CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(GTest CONFIG REQUIRED)

# vcpkg's nanodbc target name differs between versions; pick whichever exists.
if(TARGET nanodbc::nanodbc)
  set(NANODBC_TARGET nanodbc::nanodbc)
elseif(TARGET nanodbc)
  set(NANODBC_TARGET nanodbc)
else()
  message(FATAL_ERROR "nanodbc found but no usable CMake target")
endif()

# Everything except main.cpp and the benchmark program goes into a library that both the
# server and the tests link against.
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/src/main\\.cpp$")
list(FILTER CORE_SOURCES EXCLUDE REGEX ".*/src/algorithms/benchmark\\.cpp$")

add_library(visa_core STATIC ${CORE_SOURCES})
target_include_directories(visa_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(visa_core PUBLIC
  Crow::Crow nlohmann_json::nlohmann_json CURL::libcurl
  ${NANODBC_TARGET} OpenSSL::SSL OpenSSL::Crypto)

if(WIN32)
  target_compile_definitions(visa_core PUBLIC _WIN32_WINNT=0x0A00 _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(visa_core PUBLIC ws2_32 mswsock comsuppw oleaut32 ole32)
endif()
if(MSVC)
  target_compile_options(visa_core PUBLIC /utf-8 /bigobj)
endif()

add_executable(visa_api src/main.cpp)
target_link_libraries(visa_api PRIVATE visa_core)

# Copy config/ next to the executable so the server finds it at runtime.
add_custom_command(TARGET visa_api POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:visa_api>/config)

enable_testing()
if(EXISTS ${CMAKE_SOURCE_DIR}/tests/CMakeLists.txt)
  add_subdirectory(tests)
endif()
