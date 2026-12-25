#include <permit/services/condition_sets.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;
using testing::ThrowsMessage;

using ConditionSetsServiceTest = ServiceTest;

constexpr const char* set_json = R"({
  "key": "adults", "name": "Adults", "type": "userset", "conditions": {}, "id": "1",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ConditionSetsServiceTest, ListTakesATypeThatThisVersionDoesNotKnow) {
  server.then(200, "[]");
  ConditionSetListOptions options;
  options.type = ConditionSetType("groupset");
  EXPECT_THAT(client.condition_sets().list(options).items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/schema/p/e/condition_sets?type=groupset&page=1");
}

// A condition compares numbers, so each digit counts.
TEST_F(ConditionSetsServiceTest, CreateKeepsTheDigitsOfALargeNumber) {
  server.then(200, set_json);
  ConditionSetCreate adults("adults", "Adults");
  adults.conditions = {
      {"user.age", JsonObject{{"greater-than", std::int64_t{9'007'199'254'740'993}}}}};
  EXPECT_EQ(client.condition_sets().create(adults).type, ConditionSetType::userset);
  EXPECT_EQ(server.only_request().body,
            R"({"conditions":{"user.age":{"greater-than":9007199254740993}},)"
            R"("key":"adults","name":"Adults"})");
}

TEST_F(ConditionSetsServiceTest, UpdateSendsEmptyConditionsAsAValue) {
  server.then(200, set_json);
  ConditionSetUpdate changes;
  changes.conditions = JsonObject{};
  client.condition_sets().update("a|b", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/condition_sets/a%7Cb");
  EXPECT_EQ(server.only_request().body, R"({"conditions":{}})");
}

TEST_F(ConditionSetsServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const ConditionSetsService sets = client.condition_sets();
  client.close();
  ConditionSetListOptions options;
  options.search = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(sets.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(sets.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
