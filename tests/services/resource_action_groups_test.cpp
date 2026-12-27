#include <permit/services/resource_action_groups.h>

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

using ResourceActionGroupsServiceTest = ServiceTest;

constexpr const char* group_json = R"({
  "key": "c|d", "name": "Editing", "actions": ["read"], "resource_id": "2", "id": "1",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ResourceActionGroupsServiceTest, AllSendsTheFilterWithEachPage) {
  server.then(200, std::string("[") + group_json + "]").then(200, "[]");
  ResourceActionGroupListOptions options;
  options.attributes = {{"risk", 1}};
  std::vector<std::string> keys;
  for (const ResourceActionGroupRead& group : client.resource_action_groups().all("a|b", options)) {
    keys.push_back(group.key);
  }
  EXPECT_THAT(keys, ElementsAre("c|d"));

  const std::string filter = "GET /v2/schema/p/e/resources/a%7Cb/action_groups?attr_risk=1";
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, filter + "&page=1&per_page=100"),
                          Field(&Received::line, filter + "&page=2&per_page=100")));
}

TEST_F(ResourceActionGroupsServiceTest, RefusesAnAttributeWithoutOneValueBeforeTheLoop) {
  ResourceActionGroupListOptions options;
  options.attributes = {{"risk", nullptr}};
  const ResourceActionGroupsService groups = client.resource_action_groups();
  EXPECT_THROW(static_cast<void>(groups.list("a", options)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(groups.all("a", options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

// An empty list takes every action out of the group, so it must not look like one that is not set.
TEST_F(ResourceActionGroupsServiceTest, UpdateSendsAnEmptyListAndLeavesOutWhatIsNotSet) {
  server.then(200, group_json);
  ResourceActionGroupUpdate changes;
  changes.actions = std::vector<std::string>{};
  changes.description = nullptr;
  client.resource_action_groups().update("a|b", "c|d", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/resources/a%7Cb/action_groups/c%7Cd");
  EXPECT_EQ(server.only_request().body, R"({"actions":[],"description":null})");
}

TEST_F(ResourceActionGroupsServiceTest, RemoveRefusesAKeyThatNamesAnotherObject) {
  const ResourceActionGroupsService groups = client.resource_action_groups();
  EXPECT_THROW(groups.remove("doc", ".."), std::invalid_argument);
  EXPECT_THROW(groups.remove("doc", ""), std::invalid_argument);
  EXPECT_THROW(groups.remove("doc/action_groups", "editing"), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceActionGroupsServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const ResourceActionGroupsService groups = client.resource_action_groups();
  client.close();
  ResourceActionGroupListOptions options;
  options.attributes = {{"risk", nullptr}};
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(groups.list("a", options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(groups.all("a", options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
