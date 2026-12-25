# The project of a customer. PERMIT_FROM says how it gets the SDK:
#
#   package  find_package(Permit), with CMAKE_PREFIX_PATH set to where the SDK is installed
#   archive  FetchContent, with PERMIT_URL and PERMIT_SHA256 of a release archive
#   folder   add_subdirectory, with PERMIT_FOLDER set to the sources of the SDK
#
# Build it, and run the test with ctest.
cmake_minimum_required(VERSION 3.22...4.4)
project(consumer LANGUAGES CXX)

if(PERMIT_FROM STREQUAL "package")
  find_package(Permit 1.0 REQUIRED)
elseif(PERMIT_FROM STREQUAL "archive")
  include(FetchContent)
  FetchContent_Declare(Permit URL "${PERMIT_URL}" URL_HASH "SHA256=${PERMIT_SHA256}")
  FetchContent_MakeAvailable(Permit)
elseif(PERMIT_FROM STREQUAL "folder")
  add_subdirectory("${PERMIT_FOLDER}" permit)
else()
  message(FATAL_ERROR "PERMIT_FROM is '${PERMIT_FROM}'. Use package, archive or folder.")
endif()

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE Permit::Permit)
# The headers of the SDK may not give a customer a warning.
if(MSVC)
  target_compile_options(consumer PRIVATE /W4 /WX)
else()
  target_compile_options(consumer PRIVATE -Wall -Wextra -Werror)
endif()
install(TARGETS consumer)

enable_testing()
add_test(NAME consumer COMMAND consumer)
