#include <permit/services/resource_actions.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::ThrowsMessage;

using ResourceActionsServiceTest = ServiceTest;

constexpr const char* action_json = R"({
  "key": "c|d", "name": "Read", "permission_name": "a|b:c|d", "resource_id": "2", "id": "1",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ResourceActionsServiceTest, AllSendsTheFilterWithEachPage) {
  server.then(200, std::string("[") + action_json + "]").then(200, "[]");
  ResourceActionListOptions options;
  options.attributes = {{"risk", 1}};
  std::vector<std::string> keys;
  for (const ResourceActionRead& action : client.resource_actions().all("a|b", options)) {
    keys.push_back(action.key);
  }
  EXPECT_THAT(keys, ElementsAre("c|d"));

  const std::string filter = "GET /v2/schema/p/e/resources/a%7Cb/actions?attr_risk=1";
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, filter + "&page=1&per_page=100"),
                          Field(&Received::line, filter + "&page=2&per_page=100")));
}

TEST_F(ResourceActionsServiceTest, RefusesAnAttributeWithoutOneValueBeforeTheLoop) {
  ResourceActionListOptions options;
  options.attributes = {{"risk", nullptr}};
  const ResourceActionsService actions = client.resource_actions();
  EXPECT_THROW(static_cast<void>(actions.list("a", options)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(actions.all("a", options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceActionsServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, action_json);
  ResourceActionUpdate changes;
  changes.name = "Read";
  changes.attributes = nullptr;
  client.resource_actions().update("a|b", "c|d", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/resources/a%7Cb/actions/c%7Cd");
  EXPECT_EQ(server.only_request().body, R"({"attributes":null,"name":"Read"})");
}

TEST_F(ResourceActionsServiceTest, RemoveRefusesAKeyThatNamesAnotherObject) {
  const ResourceActionsService actions = client.resource_actions();
  EXPECT_THROW(actions.remove("doc", ".."), std::invalid_argument);
  EXPECT_THROW(actions.remove("doc", ""), std::invalid_argument);
  EXPECT_THROW(actions.remove("doc/actions", "read"), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceActionsServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const ResourceActionsService actions = client.resource_actions();
  client.close();
  ResourceActionListOptions options;
  options.attributes = {{"risk", nullptr}};
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(actions.list("a", options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(actions.all("a", options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
