target_sources(
  permit_tests
  PRIVATE call_test.cpp
          deadline_test.cpp
          endpoint_test.cpp
          error_body_test.cpp
          filter_text_test.cpp
          lifetime_test.cpp
          retries_test.cpp
          url_test.cpp)
