#include <permit/services/environments.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using std::chrono::milliseconds;
using testing::ElementsAre;
using testing::Field;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Optional;
using testing::ThrowsMessage;

using EnvironmentsServiceTest = ServiceTest;

constexpr const char* environment_json = R"({
  "key": "dev", "id": "1", "name": "Dev", "organization_id": "o", "project_id": "p",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

constexpr const char* statistics_json = R"({
  "key": "dev", "id": "1", "name": "Dev", "organization_id": "o", "project_id": "p",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z", "pdp_configs": [],
  "stats": {"has_decision_logs": true, "mau": 1, "policies": 2, "resources": 3, "roles": 4,
            "tenants": 5, "users": 6}
})";

constexpr const char* task_json = R"({"task_id": "t", "status": "processing"})";

EnvironmentCopy into_staging() {
  EnvironmentCopyTarget target;
  target.existing = "staging";
  return EnvironmentCopy(target);
}

TEST_F(EnvironmentsServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string("[") + environment_json + "]").then(200, "[]");
  std::vector<std::string> keys;
  for (const EnvironmentRead& environment : client.environments().all("p")) {
    keys.push_back(environment.key);
  }
  EXPECT_THAT(keys, ElementsAre("dev"));
  EXPECT_EQ(server.requests().at(1).line, "GET /v2/projects/p/envs?page=2&per_page=100");
}

TEST_F(EnvironmentsServiceTest, NoCallLooksTheScopeUp) {
  ClientOptions own = options(server);
  own.scope.reset();
  const EnvironmentsService environments = Client(own).environments();
  server.then(200, "[]")
      .then(200, environment_json)
      .then(200, environment_json)
      .then(200, environment_json)
      .then(204, "")
      .then(200, statistics_json)
      .then(201, environment_json)
      .then(202, task_json)
      .then(200, task_json);
  static_cast<void>(environments.list("shop"));
  static_cast<void>(environments.get("shop", "dev"));
  environments.create("shop", EnvironmentCreate("dev", "Dev"));
  environments.update("shop", "dev", EnvironmentUpdate());
  environments.remove("shop", "dev");
  static_cast<void>(environments.stats("shop", "dev"));
  environments.copy("shop", "dev", into_staging());
  environments.start_copy("shop", "dev", into_staging());
  static_cast<void>(environments.get_copy_result("shop", "dev", "t"));
  EXPECT_THAT(
      server.requests(),
      ElementsAre(Field(&Received::line, "GET /v2/projects/shop/envs?page=1"),
                  Field(&Received::line, "GET /v2/projects/shop/envs/dev"),
                  Field(&Received::line, "POST /v2/projects/shop/envs"),
                  Field(&Received::line, "PATCH /v2/projects/shop/envs/dev"),
                  Field(&Received::line, "DELETE /v2/projects/shop/envs/dev"),
                  Field(&Received::line, "GET /v2/projects/shop/envs/dev/stats"),
                  Field(&Received::line, "POST /v2/projects/shop/envs/dev/copy"),
                  Field(&Received::line, "POST /v2/projects/shop/envs/dev/copy/async"),
                  Field(&Received::line, "GET /v2/projects/shop/envs/dev/copy/async/t/result")));
}

TEST_F(EnvironmentsServiceTest, AFailedCopyIsATaskWithItsError) {
  server.then(200, R"({"task_id": "t", "status": "failure", "error": {
      "id": "1", "title": "Conflict", "error_code": "DUPLICATE_ENTITY", "message": "It exists"}})");
  const TaskResultEnvironmentRead task = client.environments().get_copy_result("p", "dev", "t");
  EXPECT_EQ(task.status, TaskStatus::failure);
  EXPECT_THAT(task.error, Optional(Field(&ErrorDetails::message, "It exists")));
}

TEST_F(EnvironmentsServiceTest, AWaitForACopyMakesTheTimeLimitLonger) {
  ClientOptions own = options(server);
  own.timeout = milliseconds(100);
  const EnvironmentsService environments = Client(own).environments();
  const milliseconds wait(150);
  server.then_stall().then_stall();
  EXPECT_THAT([&] { environments.start_copy("p", "dev", into_staging(), wait); },
              ThrowsMessage<TimeoutError>(HasSubstr("within 250 ms")));
  EXPECT_THAT([&] { static_cast<void>(environments.get_copy_result("p", "dev", "t", wait)); },
              ThrowsMessage<TimeoutError>(HasSubstr("within 250 ms")));
}

TEST_F(EnvironmentsServiceTest, AWaitOfLessThanZeroOrMoreThanAMinuteIsRefused) {
  const EnvironmentsService environments = client.environments();
  for (const milliseconds wait : {milliseconds(-1), milliseconds(60'001)}) {
    EXPECT_THAT([&] { environments.start_copy("p", "dev", into_staging(), wait); },
                ThrowsMessage<std::invalid_argument>(
                    "copy_environment_async: wait is not between 0 and 60 seconds"));
    EXPECT_THAT([&] { static_cast<void>(environments.get_copy_result("p", "dev", "t", wait)); },
                ThrowsMessage<std::invalid_argument>(
                    "get_copy_environment_async_result: wait is not between 0 and 60 seconds"));
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(EnvironmentsServiceTest, AClosedClientDoesNotLookAtTheWait) {
  const EnvironmentsService environments = client.environments();
  client.close();
  const milliseconds wait(-1);
  EXPECT_THAT([&] { environments.start_copy("p", "dev", into_staging(), wait); },
              ThrowsMessage<std::logic_error>("the client is closed"));
  EXPECT_THAT([&] { static_cast<void>(environments.get_copy_result("p", "dev", "t", wait)); },
              ThrowsMessage<std::logic_error>("the client is closed"));
}

}  // namespace
}  // namespace permit::test
