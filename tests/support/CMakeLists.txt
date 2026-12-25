add_library(permit_stub_server STATIC stub_server.cpp)
permit_internal_program(permit_stub_server)
target_link_libraries(permit_stub_server PUBLIC GTest::gtest $<$<PLATFORM_ID:Windows>:ws2_32>)
target_link_libraries(permit_tests PRIVATE permit_stub_server)
target_sources(permit_tests PRIVATE service_test.cpp)

# A sanitizer must be the first library of a program, so it does not work with LD_PRELOAD.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize=")
  add_library(permit_slow_dns MODULE slow_dns.cpp)
  permit_compile_options(permit_slow_dns)
  target_compile_features(permit_slow_dns PRIVATE cxx_std_17)
  target_link_libraries(permit_slow_dns PRIVATE ${CMAKE_DL_LIBS})
endif()
