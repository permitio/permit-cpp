#include <permit/services/condition_set_rules.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::ThrowsMessage;

using ConditionSetRulesServiceTest = ServiceTest;

/// Returns a rule as the API sends it.
std::string rule_json(const std::string& resource_set) {
  return R"({"key": "r", "user_set": "adults", "permission": "document:read", "resource_set": ")" +
         resource_set + R"(", "id": "1", "organization_id": "o", "project_id": "p",
         "environment_id": "e", "created_at": "2026-01-01T00:00:00Z",
         "updated_at": "2026-01-01T00:00:00Z"})";
}

// The API decides what an empty key means. Without the filter it would list the rules of all sets.
TEST_F(ConditionSetRulesServiceTest, ListSendsAnEmptyFilter) {
  server.then(200, "[]");
  ConditionSetRuleListOptions options;
  options.user_set = "";
  EXPECT_THAT(client.condition_set_rules().list(options).items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/set_rules?user_set=&page=1");
}

TEST_F(ConditionSetRulesServiceTest, CreateReturnsEveryRuleOfTheReply) {
  server.then(200, "[" + rule_json("drafts") + ", " + rule_json("reports") + "]");
  const ConditionSetRuleCreate rule("adults", "document:read", "drafts");
  EXPECT_THAT(client.condition_set_rules().create(rule),
              ElementsAre(Field(&ConditionSetRuleRead::resource_set, "drafts"),
                          Field(&ConditionSetRuleRead::resource_set, "reports")));
}

TEST_F(ConditionSetRulesServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const ConditionSetRulesService rules = client.condition_set_rules();
  client.close();
  ConditionSetRuleListOptions options;
  options.user_set = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(rules.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(rules.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
