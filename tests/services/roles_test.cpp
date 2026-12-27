#include <permit/services/roles.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Property;
using testing::Throws;
using testing::ThrowsMessage;

using RolesServiceTest = ServiceTest;

constexpr const char* role_json = R"({
  "key": "editor", "name": "Editor", "id": "1", "organization_id": "o", "project_id": "p",
  "environment_id": "e", "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(RolesServiceTest, AllSendsTheFiltersWithEachPage) {
  server.then(200, std::string("[") + role_json + "]").then(200, "[]");
  RoleListOptions options;
  options.search = "ed";
  options.attributes = {{"tier name", "a&b"}, {"level", 3}, {"active", true}};
  std::vector<std::string> keys;
  for (const RoleRead& role : client.roles().all(options)) keys.push_back(role.key);
  EXPECT_THAT(keys, ElementsAre("editor"));
  const std::string filters = "attr_active=true&attr_level=3&attr_tier%20name=a%26b&search=ed";
  EXPECT_EQ(server.requests().at(0).line,
            "GET /v2/schema/p/e/roles?" + filters + "&page=1&per_page=100");
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/schema/p/e/roles?" + filters + "&page=2&per_page=100");
}

TEST_F(RolesServiceTest, AnAttributeThatCannotBeAFilterIsRefusedBeforeTheLoop) {
  const RolesService roles = client.roles();
  RoleListOptions options;
  options.attributes = {{"tier", nullptr}};
  EXPECT_THAT([&] { static_cast<void>(roles.all(options)); },
              ThrowsMessage<std::invalid_argument>(HasSubstr("list_roles: attributes.tier")));
  options.attributes = {{"tags", JsonArray{"a"}}};
  EXPECT_THROW(static_cast<void>(roles.list(options)), std::invalid_argument);
  options.attributes = {{" ", "gold"}};
  EXPECT_THROW(static_cast<void>(roles.list(options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(RolesServiceTest, UpdateSendsAnEmptyListAndNullButNoFieldThatIsNotSet) {
  server.then(200, role_json);
  RoleUpdate changes;
  changes.permissions = std::vector<std::string>{};
  changes.description = nullptr;
  client.roles().update("editor", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/roles/editor");
  EXPECT_EQ(server.only_request().body, R"({"description":null,"permissions":[]})");
}

// A role that extends nothing has an empty list. So a reply without a list must not look like one.
TEST_F(RolesServiceTest, AncestorsThrowsForAReplyWithoutAListOfRoles) {
  const std::vector<std::string> replies = {
      "[]",
      "{}",
      R"({"data": []})",
      R"({"roles": null})",
      R"({"roles": "editor"})",
      R"({"roles": {}})",
      R"({"roles": {"data": null}})",
      R"({"roles": [null]})",
  };
  for (const std::string& reply : replies) {
    SCOPED_TRACE(reply);
    server.then(200, reply);
    EXPECT_THROW(static_cast<void>(client.roles().ancestors("editor")), UnexpectedResponseError);
  }
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(RolesServiceTest, TheApiRefusesABulkCallWithoutRoles) {
  server.then(400);
  EXPECT_THAT([&] { client.roles().bulk_replace({}); },
              Throws<ApiError>(Property(&ApiError::status, 400)));
  EXPECT_EQ(server.only_request().body, R"({"operations":[]})");
}

TEST_F(RolesServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const RolesService roles = client.roles();
  client.close();
  RoleListOptions options;
  options.attributes = {{"tier", nullptr}};
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(roles.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(roles.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
