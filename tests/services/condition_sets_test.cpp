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
using testing::SizeIs;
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

// The API makes a user set of a set without a type.
TEST_F(ConditionSetsServiceTest, CreateRefusesAResourceForAUserSet) {
  const ConditionSetsService sets = client.condition_sets();
  ConditionSetCreate drafts("drafts", "Drafts");
  drafts.resource_id = "document";
  const auto is_refused = ThrowsMessage<std::invalid_argument>(
      "create_condition_set: a user set has a resource_id, which only a resource set has. Set the "
      "type resourceset, or leave out resource_id");
  EXPECT_THAT([&] { sets.create(drafts); }, is_refused);
  drafts.type = ConditionSetType::userset;
  EXPECT_THAT([&] { sets.create(drafts); }, is_refused);
  EXPECT_THAT(server.requests(), IsEmpty());

  server.then(200, set_json).then(200, set_json);
  drafts.type = ConditionSetType::resourceset;
  sets.create(drafts);
  drafts.type = ConditionSetType("groupset");  // The API can know more types than this version.
  sets.create(drafts);
  EXPECT_THAT(server.requests(), SizeIs(2));
}

TEST_F(ConditionSetsServiceTest, UpdateSendsEmptyConditionsAsAValue) {
  server.then(200, set_json);
  ConditionSetUpdate changes;
  changes.conditions = JsonObject{};
  client.condition_sets().update("a|b", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/condition_sets/a%7Cb");
  EXPECT_EQ(server.only_request().body, R"({"conditions":{}})");
}

TEST_F(ConditionSetsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const ConditionSetsService sets = client.condition_sets();
  client.close();
  ConditionSetListOptions options;
  options.search = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(sets.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(sets.all(options)); }, is_closed);
  ConditionSetCreate drafts("drafts", "Drafts");
  drafts.resource_id = "document";
  EXPECT_THAT([&] { sets.create(drafts); }, is_closed);
}

}  // namespace
}  // namespace permit::test
