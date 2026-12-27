#ifndef PERMIT_TESTS_SUPPORT_SERVICE_TEST_H
#define PERMIT_TESTS_SUPPORT_SERVICE_TEST_H

#include <gtest/gtest.h>

#include <permit/client.h>
#include <permit/client_options.h>

#include "support/stub_server.h"

namespace permit::test {

/// A client whose API and PDP are both played by one stub server. Its scope is the project `p` and
/// the environment `e`, so no call looks the scope up.
class ServiceTest : public testing::Test {
 protected:
  /// The settings of `client`, for a test that needs a client with others. The waits between the
  /// attempts of a call are at most 1 ms.
  static ClientOptions options(const StubServer& server);

  StubServer server{};
  Client client{options(server)};
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_SUPPORT_SERVICE_TEST_H
