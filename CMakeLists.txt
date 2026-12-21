cmake_minimum_required(VERSION 3.24)
project(Permit LANGUAGES CXX)

include(CTest)
add_subdirectory(client)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
