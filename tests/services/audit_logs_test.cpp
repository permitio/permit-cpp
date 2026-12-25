#include <permit/services/audit_logs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using std::chrono::microseconds;
using std::chrono::seconds;
using testing::ElementsAre;
using testing::IsEmpty;
using testing::Property;
using testing::Throws;
using testing::ThrowsMessage;

using AuditLogsServiceTest = ServiceTest;

AuditLogListOptions between(std::optional<Timestamp> from, std::optional<Timestamp> to) {
  AuditLogListOptions options;
  options.from = from;
  options.to = to;
  return options;
}

TEST_F(AuditLogsServiceTest, SendsTheWholeSecondsThatHoldTheTimes) {
  const auto query_of = [&](microseconds from, microseconds to) {
    server.then(200, R"({"data": []})");
    EXPECT_THAT(client.audit_logs().list(between(Timestamp(from), Timestamp(to))).items, IsEmpty());
    return server.requests().back().line;
  };
  const std::string start = "GET /v2/pdps/p/e/audit_logs?";
  EXPECT_EQ(query_of(microseconds(5'999'999), microseconds(7'000'001)),
            start + "timestamp_from=5&timestamp_to=8&page=1");
  EXPECT_EQ(query_of(seconds(5), seconds(5)), start + "timestamp_from=5&timestamp_to=5&page=1");
  // The API ignores both times if one of them is 0.
  EXPECT_EQ(query_of(microseconds(-9'500'000), microseconds(-1)),
            start + "timestamp_from=1&timestamp_to=1&page=1");
}

TEST_F(AuditLogsServiceTest, RefusesTimesThatTheApiWouldIgnore) {
  const AuditLogsService audit_logs = client.audit_logs();
  const Timestamp time(seconds(5));
  const auto refuses = [&](const AuditLogListOptions& options, const std::string& message) {
    const auto is_refused = ThrowsMessage<std::invalid_argument>(message);
    EXPECT_THAT([&] { static_cast<void>(audit_logs.list(options)); }, is_refused);
    // The iterator refuses them before the loop.
    EXPECT_THAT([&] { static_cast<void>(audit_logs.all(options)); }, is_refused);
  };
  const std::string one_alone =
      "list_audit_logs: only one of from and to is set. Set both, because the API ignores one "
      "alone";
  refuses(between(time, std::nullopt), one_alone);
  refuses(between(std::nullopt, time), one_alone);
  // Also within one second, where the whole seconds are in the right order.
  refuses(between(time + microseconds(2), time + microseconds(1)),
          "list_audit_logs: to is before from");
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(AuditLogsServiceTest, AllGivesTheAuditLogsUpToTheLimitOfTheApi) {
  server
      .then(200, R"({"data": [{
        "id": "1", "org_id": "o", "project_id": "p", "env_id": "e", "action": "read",
        "timestamp": "2026-01-01T00:00:00Z"
      }]})")
      .then(400, R"({"error_code": "MAX_RESULTS"})");
  AuditLogListOptions options;
  options.action = "read";
  std::vector<std::string> actions;
  const auto read_all = [&] {
    for (const AuditLogRead& log : client.audit_logs().all(options)) {
      actions.push_back(log.action.value_or(""));
    }
  };
  EXPECT_THAT(read_all, Throws<ApiError>(Property(&ApiError::status, 400)));
  EXPECT_THAT(actions, ElementsAre("read"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/pdps/p/e/audit_logs?action=read&page=2&per_page=100");
}

TEST_F(AuditLogsServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const AuditLogsService audit_logs = client.audit_logs();
  client.close();
  const AuditLogListOptions options = between(Timestamp(seconds(5)), std::nullopt);
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(audit_logs.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(audit_logs.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
