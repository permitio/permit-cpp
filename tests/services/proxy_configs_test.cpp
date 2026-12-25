#include <permit/services/proxy_configs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ProxyConfigsServiceTest = ServiceTest;

TEST_F(ProxyConfigsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.proxy_configs());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
