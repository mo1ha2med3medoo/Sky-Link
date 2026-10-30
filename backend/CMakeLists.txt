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

add_executable(visa_api src/main.cpp)
target_include_directories(visa_api PRIVATE src)
target_link_libraries(visa_api PRIVATE
  Crow::Crow nlohmann_json::nlohmann_json CURL::libcurl
  ${NANODBC_TARGET} OpenSSL::SSL OpenSSL::Crypto)

if(WIN32)
  target_compile_definitions(visa_api PRIVATE _WIN32_WINNT=0x0A00 _CRT_SECURE_NO_WARNINGS)
  target_link_libraries(visa_api PRIVATE ws2_32 mswsock comsuppw oleaut32 ole32)
endif()
if(MSVC)
  target_compile_options(visa_api PRIVATE /utf-8)
endif()

# Copy config/ next to the executable so the server finds it at runtime.
add_custom_command(TARGET visa_api POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:visa_api>/config)

enable_testing()
if(EXISTS ${CMAKE_SOURCE_DIR}/tests/CMakeLists.txt)
  add_subdirectory(tests)
endif()
