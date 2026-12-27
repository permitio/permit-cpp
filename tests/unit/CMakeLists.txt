target_sources(permit_tests PRIVATE version_test.cpp)
set_source_files_properties(version_test.cpp TARGET_DIRECTORY permit_tests
                            PROPERTIES COMPILE_DEFINITIONS PROJECT_VERSION="${PROJECT_VERSION}")

add_subdirectory(json)
add_subdirectory(core)
add_subdirectory(models)
add_subdirectory(client)
add_subdirectory(checks)
