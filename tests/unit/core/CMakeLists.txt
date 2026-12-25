target_sources(
  permit_tests
  PRIVATE call_test.cpp
          curl_transport_test.cpp
          deadline_test.cpp
          endpoint_test.cpp
          error_body_test.cpp
          failures_test.cpp
          filter_text_test.cpp
          lifetime_test.cpp
          log_test.cpp
          redactor_test.cpp
          retries_test.cpp
          support_test.cpp
          url_test.cpp)

# Measures many callers at once. It is no test: docs/http-client.md says how to run it.
add_executable(permit_load load.cpp)
permit_internal_program(permit_load)
target_link_libraries(permit_load PRIVATE permit_stub_server)

# The TLS tests start `openssl s_server`. The one of LibreSSL cannot take a free port.
find_program(PERMIT_OPENSSL openssl)
if(PERMIT_OPENSSL AND NOT WIN32)
  execute_process(COMMAND "${PERMIT_OPENSSL}" version OUTPUT_VARIABLE openssl_version)
endif()
if(openssl_version MATCHES "^OpenSSL ")
  # tls_test.cpp has the function reset_with_folder, so that a test can choose the folder with
  # certificates that libcurl has as its default. That needs an own copy of the transport.
  set(transport "${PROJECT_SOURCE_DIR}/src/core/curl_transport.cpp")
  target_sources(permit_tests PRIVATE tls_test.cpp "${transport}")
  target_link_libraries(permit_tests PRIVATE CURL::libcurl)
  set_source_files_properties(
    tls_test.cpp TARGET_DIRECTORY permit_tests
    PROPERTIES COMPILE_DEFINITIONS "PERMIT_OPENSSL=\"${PERMIT_OPENSSL}\"")
  set_source_files_properties(
    "${transport}" TARGET_DIRECTORY permit_tests
    PROPERTIES COMPILE_DEFINITIONS "curl_easy_reset=reset_with_folder")
else()
  message(STATUS "The TLS tests are not built: they need the openssl command of OpenSSL")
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
