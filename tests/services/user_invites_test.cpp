#include <permit/services/user_invites.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using UserInvitesServiceTest = ServiceTest;

TEST_F(UserInvitesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.user_invites());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
