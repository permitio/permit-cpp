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

// Without the filter, the API would list the rules of all sets.
TEST_F(ConditionSetRulesServiceTest, ABlankFilterThrowsBeforeTheLoop) {
  ConditionSetRuleListOptions options;
  options.user_set = "";
  EXPECT_THAT([&] { static_cast<void>(client.condition_set_rules().all(options)); },
              ThrowsMessage<std::invalid_argument>(
                  "list_set_permissions: user_set is blank. Give it a value, or leave it out"));
  EXPECT_THAT(server.requests(), IsEmpty());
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
