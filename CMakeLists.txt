cmake_minimum_required(VERSION 3.22...4.4)

# The version stands only in the header.
file(STRINGS include/permit/version.h version_line REGEX "^#define PERMIT_VERSION ")
if(NOT version_line MATCHES "^#define PERMIT_VERSION \"([0-9]+\\.[0-9]+\\.[0-9]+)\"$")
  message(FATAL_ERROR "include/permit/version.h needs a line such as "
                      "#define PERMIT_VERSION \"1.2.3\"")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS include/permit/version.h)

project(
  Permit
  VERSION "${CMAKE_MATCH_1}"
  DESCRIPTION "Permit.io SDK for C++"
  HOMEPAGE_URL "https://github.com/permitio/permit-cpp"
  LANGUAGES CXX)

option(PERMIT_USE_SYSTEM_JSON "Use an installed nlohmann_json in place of third_party/" OFF)
option(PERMIT_WERROR "Treat the warnings of our own code as errors" OFF)

find_package(CURL 7.87 REQUIRED)
if(PERMIT_USE_SYSTEM_JSON)
  # Older ones can collide with another copy in one program.
  find_package(nlohmann_json 3.12.0 REQUIRED)
endif()

include(cmake/PermitTargets.cmake)
add_subdirectory(src)

if(PROJECT_IS_TOP_LEVEL)
  include(cmake/PermitInstall.cmake)

  option(BUILD_TESTING "Build the tests and the examples" ON)
  option(PERMIT_FUZZ "Build the fuzz targets, which needs the Clang of LLVM" OFF)

  # The archive of a release has no tests.
  if(BUILD_TESTING AND EXISTS "${PROJECT_SOURCE_DIR}/tests/CMakeLists.txt")
    enable_testing()
    add_subdirectory(tests)
    add_subdirectory(examples)
  endif()
  if(PERMIT_FUZZ)
    add_subdirectory(fuzz)
  endif()
endif()
