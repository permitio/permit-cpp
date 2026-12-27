#include <permit/services/policy_guards.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using std::chrono::milliseconds;
using testing::Field;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Optional;
using testing::StrEq;
using testing::ThrowsMessage;

using PolicyGuardsServiceTest = ServiceTest;

TEST_F(PolicyGuardsServiceTest, NeedsNeitherAProjectNorAnEnvironment) {
  ClientOptions settings = options(server);
  settings.scope.reset();
  server.then(200, "[]");
  EXPECT_THAT(Client(settings).policy_guards().list_scopes().items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/policy_guards/scopes?page=1");
}

TEST_F(PolicyGuardsServiceTest, ATaskThatFailedIsAResult) {
  server.then(200, R"({"task_id": "t", "status": "failure", "result": null, "error": {
    "id": "e", "title": "Failed", "error_code": "UNEXPECTED_ERROR", "message": "No such project"
  }})");
  const TaskResultPolicyGuardScopeRead task = client.policy_guards().associate_project(
      "s", PolicyGuardScopeAssociate("p1"), std::chrono::seconds(1));
  EXPECT_EQ(task.status, TaskStatus::failure);
  EXPECT_FALSE(task.result.has_value());
  EXPECT_THAT(task.error, Optional(Field(&ErrorDetails::message, "No such project")));
}

TEST_F(PolicyGuardsServiceTest, TheWaitIsOnTopOfTheTimeLimit) {
  server.then_stall().then_stall();
  const PolicyGuardsService hurried = client.with_timeout(milliseconds(20)).policy_guards();
  const milliseconds wait(100);
  const auto ends_after_both = ThrowsMessage<TimeoutError>(HasSubstr("within 120 ms"));
  EXPECT_THAT([&] { hurried.associate_project("s", PolicyGuardScopeAssociate("p1"), wait); },
              ends_after_both);
  EXPECT_THAT([&] { hurried.create_rule("s", PolicyGuardRuleCreate("doc", "read", true), wait); },
              ends_after_both);
}

TEST_F(PolicyGuardsServiceTest, RefusesAWaitThatIsNegativeOrLongerThanAMinute) {
  const PolicyGuardsService guards = client.policy_guards();
  for (const milliseconds wait : {milliseconds(-1), milliseconds(60'001)}) {
    EXPECT_THAT([&] { guards.associate_project("s", PolicyGuardScopeAssociate("p1"), wait); },
                ThrowsMessage<std::invalid_argument>(
                    StrEq("associate_policy_guard_scope: wait is not between 0 and 60 seconds")));
    EXPECT_THAT([&] { guards.create_rule("s", PolicyGuardRuleCreate("doc", "read", true), wait); },
                ThrowsMessage<std::invalid_argument>(
                    StrEq("create_policy_guard_rule: wait is not between 0 and 60 seconds")));
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(PolicyGuardsServiceTest, AClosedClientDoesNotLookAtTheWait) {
  const PolicyGuardsService guards = client.policy_guards();
  client.close();
  const milliseconds wait(-1);
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { guards.associate_project("s", PolicyGuardScopeAssociate("p1"), wait); },
              is_closed);
  EXPECT_THAT([&] { guards.create_rule("s", PolicyGuardRuleCreate("doc", "read", true), wait); },
              is_closed);
}

}  // namespace
}  // namespace permit::test
