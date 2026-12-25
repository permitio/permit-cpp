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

AuditLogListOptions wrong_order() {
  AuditLogListOptions options;
  options.from = Timestamp(microseconds(5'000'002));
  options.to = Timestamp(microseconds(5'000'001));
  return options;
}

TEST_F(AuditLogsServiceTest, SendsTheWholeSecondsThatHoldTheTimes) {
  const auto query_of = [&](std::optional<microseconds> from, std::optional<microseconds> to) {
    AuditLogListOptions options;
    if (from) options.from = Timestamp(*from);
    if (to) options.to = Timestamp(*to);
    server.then(200, R"({"data": []})");
    EXPECT_THAT(client.audit_logs().list(options).items, IsEmpty());
    return server.requests().back().line;
  };
  const std::string start = "GET /v2/pdps/p/e/audit_logs?";
  EXPECT_EQ(query_of(microseconds(5'999'999), microseconds(7'000'001)),
            start + "timestamp_from=5&timestamp_to=8&page=1");
  EXPECT_EQ(query_of(seconds(5), seconds(5)), start + "timestamp_from=5&timestamp_to=5&page=1");
  // The API ignores both times if one of them is missing or 0.
  EXPECT_EQ(query_of(microseconds(-9'500'000), microseconds(-1)),
            start + "timestamp_from=1&timestamp_to=1&page=1");
  EXPECT_EQ(query_of(microseconds(5'999'999), std::nullopt),
            start + "timestamp_from=5&timestamp_to=253402300799&page=1");
  EXPECT_EQ(query_of(std::nullopt, microseconds(7'000'001)),
            start + "timestamp_from=1&timestamp_to=8&page=1");
}

TEST_F(AuditLogsServiceTest, RefusesTimesInTheWrongOrder) {
  const AuditLogsService audit_logs = client.audit_logs();
  // They are within one second, so the whole seconds are in the right order.
  const AuditLogListOptions options = wrong_order();
  const auto is_refused =
      ThrowsMessage<std::invalid_argument>("list_audit_logs: to is before from");
  EXPECT_THAT([&] { static_cast<void>(audit_logs.list(options)); }, is_refused);
  // The iterator refuses them before the loop.
  EXPECT_THAT([&] { static_cast<void>(audit_logs.all(options)); }, is_refused);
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
  const AuditLogListOptions options = wrong_order();
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(audit_logs.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(audit_logs.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
