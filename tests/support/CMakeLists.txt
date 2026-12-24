target_sources(permit_tests PRIVATE stub_server.cpp)

# A sanitizer must be the first library of a program, so it does not work with LD_PRELOAD.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize=")
  add_library(permit_slow_dns MODULE slow_dns.cpp)
  permit_compile_options(permit_slow_dns)
  target_compile_features(permit_slow_dns PRIVATE cxx_std_17)
  target_link_libraries(permit_slow_dns PRIVATE ${CMAKE_DL_LIBS})
endif()
