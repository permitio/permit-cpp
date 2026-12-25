#include <permit/services/users.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using UsersServiceTest = ServiceTest;

TEST_F(UsersServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.users());
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.users().wait_for_sync(wait)), std::logic_error);
}

}  // namespace
}  // namespace permit::test
