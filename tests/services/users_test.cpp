#include <permit/services/users.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::Property;
using testing::SizeIs;
using testing::Throws;
using testing::ThrowsMessage;

using UsersServiceTest = ServiceTest;

constexpr const char* user_json = R"({
  "key": "a|b", "email": "a@example.com", "id": "1", "organization_id": "o", "project_id": "p",
  "environment_id": "e", "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

constexpr const char* assignment_json = R"({
  "user": "a|b", "role": "admin", "tenant": "acme", "id": "1", "user_id": "2", "role_id": "3",
  "tenant_id": "4", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z"
})";

TEST_F(UsersServiceTest, GetSendsTheKeyAsOneSegment) {
  server.then(200, user_json);
  const UserRead user = client.users().get("a|b");
  EXPECT_EQ(user.email, "a@example.com");
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/users/a%7Cb");
}

TEST_F(UsersServiceTest, GetOfABlankKeySendsNothing) {
  EXPECT_THROW(static_cast<void>(client.users().get(" ")), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, AnEmptyRoleListsTheUsersWithoutOne) {
  server.then(200, R"({"data": []})");
  UserListOptions options;
  options.role = "";
  EXPECT_THAT(client.users().list(options).items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/users?role=&page=1");
}

TEST_F(UsersServiceTest, ABlankSearchThrowsBeforeTheLoop) {
  UserListOptions options;
  options.search = "";
  EXPECT_THROW(static_cast<void>(client.users().all(options)), std::invalid_argument);
  options.search = "a";
  options.search_operator = SearchOperator("");
  EXPECT_THROW(static_cast<void>(client.users().all(options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string(R"({"data": [)") + user_json + "]}").then(200, R"({"data": []})");
  std::vector<std::string> keys;
  for (const UserRead& user : client.users().all()) keys.push_back(user.key);
  EXPECT_THAT(keys, ElementsAre("a|b"));
  EXPECT_EQ(server.requests().at(1).line, "GET /v2/facts/p/e/users?page=2&per_page=100");
}

TEST_F(UsersServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, user_json);
  UserUpdate changes;
  changes.first_name = "Anna";
  changes.email = nullptr;
  client.users().update("a|b", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/facts/p/e/users/a%7Cb");
  EXPECT_EQ(server.only_request().body, R"({"email":null,"first_name":"Anna"})");
}

TEST_F(UsersServiceTest, SyncSaysWhetherItCreatedTheUser) {
  server.then(201, user_json).then(200, user_json);
  EXPECT_TRUE(client.users().sync(UserCreate("a|b")).created);
  EXPECT_FALSE(client.users().sync(UserCreate("a|b")).created);
}

TEST_F(UsersServiceTest, SyncTakesTheKeyOfTheUserAsOneSegment) {
  EXPECT_THROW(client.users().sync(UserCreate("a/b")), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, AssignRoleIsSentAgainAfterAnUnclearFailure) {
  server.then(503).then(200, assignment_json);
  EXPECT_EQ(client.users().assign_role("a|b", UserRoleCreate("admin")).role, "admin");
  EXPECT_THAT(server.requests(), SizeIs(2));
}

// The API answers 409 the second time, so the caller would see a conflict with their own call.
TEST_F(UsersServiceTest, AssignRoleAddsAUserToATenantOnlyOnce) {
  server.then(503);
  UserRoleCreate member("__role_tenant_association");
  member.tenant = "acme";
  EXPECT_THROW(client.users().assign_role("a|b", member), ServerError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(UsersServiceTest, GetAssignedRolesRefusesABlankKeyBeforeTheLoop) {
  const UsersService users = client.users();
  // The user is an argument that every call needs, so there is nothing to leave out.
  EXPECT_THAT([&] { static_cast<void>(users.get_assigned_roles(" ")); },
              ThrowsMessage<std::invalid_argument>("list_role_assignments: user is blank"));
  EXPECT_THROW(static_cast<void>(users.get_assigned_roles("a", "")), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UsersServiceTest, GetAssignedRolesAsksTheApiAlsoOnACopyThatWaits) {
  const StubServer pdp;
  ClientOptions settings = options(server);
  settings.pdp_url = pdp.url();
  settings.facts_via_pdp = true;
  const UsersService waiting =
      Client(settings).users().wait_for_sync(SyncWait(std::chrono::seconds(1)));

  server.then(200, std::string("[") + assignment_json + "]").then(200, "[]");
  const Paged<RoleAssignmentRead> roles = waiting.get_assigned_roles("a|b", "acme");
  EXPECT_THAT(std::vector<RoleAssignmentRead>(roles.begin(), roles.end()),
              ElementsAre(Field(&RoleAssignmentRead::role, "admin")));

  const Received first = server.requests().at(0);
  EXPECT_EQ(first.line,
            "GET /v2/facts/p/e/role_assignments?tenant=acme&user=a%7Cb&page=1&per_page=1000");
  EXPECT_EQ(first.header("X-Wait-Timeout"), "");
  EXPECT_THAT(pdp.requests(), IsEmpty());
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(UsersServiceTest, TheApiRefusesABulkCallWithoutUsers) {
  const std::string refusal = R"({"detail": "No operations requested"})";
  server.then(400, refusal).then(400, refusal).then(400, refusal);
  const UsersService users = client.users();
  const auto is_refused = Throws<ApiError>(Property(&ApiError::status, 400));
  EXPECT_THAT([&] { users.bulk_create({}); }, is_refused);
  EXPECT_THAT([&] { users.bulk_replace({}); }, is_refused);
  EXPECT_THAT([&] { users.bulk_delete({}); }, is_refused);
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::body, R"({"operations":[]})"),
                                             Field(&Received::body, R"({"operations":[]})"),
                                             Field(&Received::body, R"({"idents":[]})")));
}

TEST_F(UsersServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.users().wait_for_sync(wait)), std::logic_error);
}

TEST_F(UsersServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const UsersService users = client.users();
  client.close();
  UserListOptions options;
  options.search = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(users.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(users.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(users.get_assigned_roles(" ")); }, is_closed);
  UserRoleCreate role("admin");
  role.tenant = "";
  UserCreate user("anna");
  user.role_assignments = {role};
  EXPECT_THAT([&] { users.create(user); }, is_closed);
  EXPECT_THAT([&] { users.sync(user); }, is_closed);
  EXPECT_THAT([&] { users.bulk_create({user}); }, is_closed);
  EXPECT_THAT([&] { users.bulk_replace({user}); }, is_closed);
  EXPECT_THAT([&] { users.assign_role("anna", role); }, is_closed);
  EXPECT_THAT([&] { users.unassign_role("anna", UserRoleRemove("admin", "")); }, is_closed);
}

}  // namespace
}  // namespace permit::test
