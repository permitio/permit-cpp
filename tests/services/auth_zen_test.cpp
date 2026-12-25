#include <permit/services/auth_zen.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using AuthZenServiceTest = ServiceTest;

TEST_F(AuthZenServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.auth_zen());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
