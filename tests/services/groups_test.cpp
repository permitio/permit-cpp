#include <permit/services/groups.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::SizeIs;
using testing::ThrowsMessage;

using GroupsServiceTest = ServiceTest;

constexpr const char* group_json = R"({"group_instance_key": "support", "group_tenant": "acme"})";

// Both are texts, so the compiler does not find two that are in the wrong places.
TEST_F(GroupsServiceTest, TheUserComesBeforeTheGroup) {
  server.then(200, group_json).then(204, "");
  const GroupsService groups = client.groups();
  groups.assign_user_to_group("anna", "team:support", GroupAssignUser("acme"));
  groups.remove_user_from_group("anna", "team:support", GroupAssignUser("acme"));
  EXPECT_THAT(
      server.requests(),
      ElementsAre(
          Field(&Received::line, "PUT /v2/schema/p/e/groups/team%3Asupport/users/anna"),
          Field(&Received::line, "DELETE /v2/schema/p/e/groups/team%3Asupport/users/anna")));
}

TEST_F(GroupsServiceTest, ABlankFilterIsRefusedBeforeTheLoop) {
  const GroupsService groups = client.groups();
  GroupListOptions of_a_tenant;
  of_a_tenant.tenant = "";
  EXPECT_THROW(static_cast<void>(groups.all(of_a_tenant)), std::invalid_argument);
  GroupListOptions of_a_type;
  of_a_type.resource = " ";
  EXPECT_THROW(static_cast<void>(groups.all(of_a_type)), std::invalid_argument);
  GroupListOptions with_a_text;
  with_a_text.search = "";
  EXPECT_THROW(static_cast<void>(groups.all(with_a_text)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(GroupsServiceTest, ABlankGroupIsRefusedWhenTheLoopStarts) {
  const GroupsService groups = client.groups();
  EXPECT_THROW(static_cast<void>(groups.all_users(" ").begin()), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(groups.all_roles(" ").begin()), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(groups.all_children(" ").begin()), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(groups.all_parents(" ").begin()), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(GroupsServiceTest, AssignRoleToGroupIsSentAgainAfterAnUnclearFailure) {
  server.then(503).then(200, group_json);
  const GroupAddRole role("editor", "budget", "document", "acme");
  EXPECT_EQ(client.groups().assign_role_to_group("support", role).group_instance_key, "support");
  EXPECT_THAT(server.requests(), SizeIs(2));
}

// The API answers 409 the second time, so the caller would see a conflict with their own call.
TEST_F(GroupsServiceTest, JoinGroupIsSentOnlyOnceAfterAnUnclearFailure) {
  server.then(503);
  EXPECT_THROW(client.groups().join_group("backend", GroupAssignment("engineering")), ServerError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(GroupsServiceTest, ARoleOnABlankObjectIsNotSent) {
  const GroupsService groups = client.groups();
  const GroupAddRole role("editor", "", "document", "acme");
  const auto is_refused = ThrowsMessage<std::invalid_argument>(
      "GroupAddRole.resource_instance is blank. Give it a value");
  EXPECT_THAT([&] { groups.assign_role_to_group("support", role); }, is_refused);
  EXPECT_THAT([&] { groups.remove_role_from_group("support", role); }, is_refused);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(GroupsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const GroupsService groups = client.groups();
  client.close();
  GroupListOptions options;
  options.tenant = " ";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(groups.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(groups.all(options)); }, is_closed);
  const GroupAddRole role("editor", "budget", "document", " ");
  EXPECT_THAT([&] { groups.assign_role_to_group("support", role); }, is_closed);
  EXPECT_THAT([&] { groups.remove_role_from_group("support", role); }, is_closed);
}

}  // namespace
}  // namespace permit::test
