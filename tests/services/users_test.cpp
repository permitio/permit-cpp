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

constexpr const char* user_json = R"({
  "key": "a|b", "email": "a@example.com", "id": "1", "organization_id": "o", "project_id": "p",
  "environment_id": "e", "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(UsersServiceTest, GetSendsTheKeyAsOneSegment) {
  server.then(200, user_json);
  const UserRead user = client.users().get("a|b");
  EXPECT_EQ(user.email, "a@example.com");
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/users/a%7Cb");
}

TEST_F(UsersServiceTest, GetOfABlankKeySendsNothing) {
  EXPECT_THROW(static_cast<void>(client.users().get(" ")), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.users().wait_for_sync(wait)), std::logic_error);
}

}  // namespace
}  // namespace permit::test
