include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz
  URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5)
set(INSTALL_GTEST OFF)
set(gtest_force_shared_crt ON)
FetchContent_MakeAvailable(googletest)

# Some tests start a server that is written in Python.
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)

# All programs go here, also those of the folders below.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

# This folder has only generated files.
include(generated/sources.cmake)

# Each folder adds its tests by name: target_sources(permit_tests PRIVATE json_test.cpp)
add_executable(permit_tests)
permit_internal_program(permit_tests)
target_link_libraries(permit_tests PRIVATE GTest::gmock_main)

add_subdirectory(support)
add_subdirectory(unit)
add_subdirectory(services)
add_subdirectory(conformance)
add_subdirectory(compile_fail)

include(GoogleTest)
gtest_discover_tests(
  permit_tests
  DISCOVERY_MODE PRE_TEST
  DISCOVERY_TIMEOUT 60
  PROPERTIES TIMEOUT 60)
