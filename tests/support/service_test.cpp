#include "support/service_test.h"

#include <chrono>

namespace permit::test {

ClientOptions ServiceTest::options(const StubServer& server) {
  ClientOptions options;
  options.api_key = "permit_key_of_a_test";
  options.api_url = server.url();
  options.pdp_url = server.url();
  options.timeout = std::chrono::seconds(10);
  options.retry.max_backoff = std::chrono::milliseconds(1);
  options.scope = Scope("p", "e");
  return options;
}

}  // namespace permit::test
