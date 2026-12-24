target_sources(
  permit_tests
  PRIVATE enums_test.cpp
          objects_test.cpp
          proxy_config_secret_test.cpp
          routes_test.cpp
          unions_test.cpp
          wire_values_test.cpp
          "${PROJECT_SOURCE_DIR}/tests/conformance/values.cpp"
          ${PERMIT_GENERATED_TEST_SOURCES})
