add_library(permit STATIC)
add_library(Permit::Permit ALIAS permit)

permit_compile_options(permit)
target_compile_features(permit PUBLIC cxx_std_17)
set_target_properties(permit PROPERTIES EXPORT_NAME Permit POSITION_INDEPENDENT_CODE ON)
target_include_directories(
  permit
  PUBLIC "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(permit SYSTEM PRIVATE "${permit_json_folder}")
target_link_libraries(permit PRIVATE CURL::libcurl)

# Each folder adds its sources by name: target_sources(permit PRIVATE json.cpp)
add_subdirectory(json)
add_subdirectory(core)
add_subdirectory(models)
add_subdirectory(client)
add_subdirectory(checks)
add_subdirectory(services)

# This folder has only generated files.
include(generated/sources.cmake)
target_sources(permit PRIVATE ${PERMIT_GENERATED_SOURCES})
