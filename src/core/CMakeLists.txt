target_sources(
  permit
  PRIVATE call.cpp
          curl_transport.cpp
          endpoint.cpp
          error_body.cpp
          failures.cpp
          filter_text.cpp
          lifetime.cpp
          log.cpp
          redactor.cpp
          retries.cpp
          url.cpp)
