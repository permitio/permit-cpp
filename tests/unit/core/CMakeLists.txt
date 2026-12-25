target_sources(
  permit_tests
  PRIVATE call_test.cpp
          curl_transport_test.cpp
          deadline_test.cpp
          endpoint_test.cpp
          environment_test.cpp
          error_body_test.cpp
          failures_test.cpp
          filter_text_test.cpp
          lifetime_test.cpp
          log_test.cpp
          redactor_test.cpp
          retries_test.cpp
          support_test.cpp
          tls_test.cpp
          url_test.cpp)

# Measures many callers at once. It is no test: docs/http-client.md says how to run it.
add_executable(permit_load load.cpp)
permit_internal_program(permit_load)
target_link_libraries(permit_load PRIVATE permit_stub_server)

# The server of the TLS tests makes its certificate with the command openssl.
find_program(PERMIT_OPENSSL openssl REQUIRED)
set(tls_definitions
    "PERMIT_OPENSSL=\"${PERMIT_OPENSSL}\"" "PERMIT_PYTHON=\"${Python3_EXECUTABLE}\""
    "PERMIT_TLS_SERVER=\"${PROJECT_SOURCE_DIR}/tests/support/tls_server.py\"")
set_source_files_properties(
  tls_test.cpp TARGET_DIRECTORY permit_tests PROPERTIES COMPILE_DEFINITIONS "${tls_definitions}")
target_link_libraries(permit_tests PRIVATE CURL::libcurl)
if(NOT WIN32)
  # curl_defaults.cpp has the function reset_with_defaults, so that a test can choose the defaults
  # of libcurl. That needs an own copy of the transport.
  set(transport "${PROJECT_SOURCE_DIR}/src/core/curl_transport.cpp")
  target_sources(permit_tests PRIVATE "${transport}"
                                      "${PROJECT_SOURCE_DIR}/tests/support/curl_defaults.cpp")
  set_source_files_properties(
    "${transport}" TARGET_DIRECTORY permit_tests
    PROPERTIES COMPILE_DEFINITIONS "curl_easy_reset=reset_with_defaults")
endif()

if(TARGET permit_slow_dns)
  add_executable(permit_slow_dns_tests slow_dns_test.cpp)
  permit_internal_program(permit_slow_dns_tests)
  target_link_libraries(permit_slow_dns_tests PRIVATE CURL::libcurl GTest::gtest_main)
  add_dependencies(permit_slow_dns_tests permit_slow_dns)
  add_test(NAME permit_slow_dns_tests COMMAND permit_slow_dns_tests)
  set_tests_properties(
    permit_slow_dns_tests PROPERTIES ENVIRONMENT "LD_PRELOAD=$<TARGET_FILE:permit_slow_dns>"
                                     TIMEOUT 60)
endif()
