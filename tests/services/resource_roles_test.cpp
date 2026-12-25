#include <permit/services/resource_roles.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;

using ResourceRolesServiceTest = ServiceTest;

constexpr const char* role_json = R"({
  "key": "editor", "name": "Editor", "resource": "document", "resource_id": "2", "id": "1",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ResourceRolesServiceTest, GetSendsTheResourceBeforeTheRole) {
  server.then(200, role_json);
  EXPECT_EQ(client.resource_roles().get("doc|1", "editor").resource, "document");
  EXPECT_EQ(server.only_request().line, "GET /v2/schema/p/e/resources/doc%7C1/roles/editor");
}

TEST_F(ResourceRolesServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string("[") + role_json + "]").then(200, "[]");
  std::vector<std::string> keys;
  for (const ResourceRoleRead& role : client.resource_roles().all("document")) {
    keys.push_back(role.key);
  }
  EXPECT_THAT(keys, ElementsAre("editor"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/schema/p/e/resources/document/roles?page=2&per_page=100");
}

TEST_F(ResourceRolesServiceTest, DescendantsThrowsForAReplyWithoutAListOfRoles) {
  server.then(200, "{}");
  EXPECT_THROW(static_cast<void>(client.resource_roles().descendants("document", "editor")),
               UnexpectedResponseError);
}

// create_role_derivation does not keep the settings of a rule, so this is the way to set them.
TEST_F(ResourceRolesServiceTest, UpdateSendsTheSettingsOfADerivation) {
  server.then(200, role_json);
  RoleDerivationSettings settings;
  settings.no_direct_roles_on_object = true;
  DerivedRoleRuleCreate rule("owner", "folder", "parent");
  rule.settings = settings;
  DerivedRoleBlockEdit derivations;
  derivations.users_with_role = {rule};
  ResourceRoleUpdate changes;
  changes.granted_to = derivations;
  client.resource_roles().update("document", "editor", changes);
  EXPECT_EQ(
      server.only_request().body,
      R"({"granted_to":{"users_with_role":[{"linked_by_relation":"parent",)"
      R"("on_resource":"folder","role":"owner","when":{"no_direct_roles_on_object":true}}]}})");
}

TEST_F(ResourceRolesServiceTest, ConditionsThatAreNotSetAreSentAsFalse) {
  server.then(200, R"({"no_direct_roles_on_object": false})");
  const RoleDerivationSettings conditions =
      client.resource_roles().update_role_derivation_conditions("document", "editor", {});
  EXPECT_EQ(conditions.no_direct_roles_on_object.value(), false);
  EXPECT_EQ(server.only_request().line,
            "PUT /v2/schema/p/e/resources/document/roles/editor/implicit_grants/conditions");
  EXPECT_EQ(server.only_request().body, R"({"no_direct_roles_on_object":false})");
}

}  // namespace
}  // namespace permit::test
