#include <permit/services/tenants.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using TenantsServiceTest = ServiceTest;

TEST_F(TenantsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.tenants());
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(TenantsServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.tenants().wait_for_sync(wait)), std::logic_error);
}

}  // namespace
}  // namespace permit::test
