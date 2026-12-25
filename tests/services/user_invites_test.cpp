#include <permit/services/user_invites.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::AllOf;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::ThrowsMessage;

using UserInvitesServiceTest = ServiceTest;

constexpr const char* invite_json = R"({
  "email": "a@example.com", "status": "pending", "role_id": "r", "tenant_id": "t", "key": null,
  "first_name": null, "last_name": null, "resource_instance_id": null, "id": "1",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

constexpr const char* user_json = R"({
  "key": "anna", "id": "1", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

/// Changes that name each field that the API could clear.
UserInviteUpdate complete_changes() {
  UserInviteUpdate changes("a@example.com", "r", "t", UserInviteStatus::pending);
  changes.first_name = "Anna";
  changes.key = nullptr;
  changes.last_name = nullptr;
  changes.resource_instance_id = nullptr;
  return changes;
}

TEST_F(UserInvitesServiceTest, AllSendsTheFiltersWithEachPage) {
  server.then(200, std::string(R"({"data": [)") + invite_json + "]}").then(200, R"({"data": []})");
  UserInviteListOptions options;
  options.role = "admin";
  options.search = "a b";
  options.tenant = "acme";
  std::vector<std::string> ids;
  for (const UserInviteRead& invite : client.user_invites().all(options)) ids.push_back(invite.id);
  EXPECT_THAT(ids, ElementsAre("1"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/facts/p/e/user_invites?role=admin&search=a%20b&tenant=acme&page=2"
            "&per_page=100");
}

TEST_F(UserInvitesServiceTest, ABlankFilterThrowsBeforeTheLoop) {
  const UserInvitesService invites = client.user_invites();
  UserInviteListOptions of_role;
  of_role.role = "";
  UserInviteListOptions of_tenant;
  of_tenant.tenant = " ";
  UserInviteListOptions with_a_text;
  with_a_text.search = "";
  EXPECT_THROW(static_cast<void>(invites.all(of_role)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(invites.all(with_a_text)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(invites.all(of_tenant)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UserInvitesServiceTest, CreateSendsNullForAFieldThatIsNotSet) {
  server.then(200, invite_json);
  UserInviteCreate invite("a@example.com", "r", "t", UserInviteStatus::pending);
  invite.key = "anna";
  EXPECT_EQ(client.user_invites().create(invite).status, UserInviteStatus::pending);
  EXPECT_EQ(server.only_request().body,
            R"({"email":"a@example.com","first_name":null,"key":"anna","last_name":null,)"
            R"("resource_instance_id":null,"role_id":"r","status":"pending","tenant_id":"t"})");
}

TEST_F(UserInvitesServiceTest, UpdateSendsNullForAClearedField) {
  server.then(200, invite_json);
  client.user_invites().update("1", complete_changes());
  EXPECT_EQ(server.only_request().line, "PATCH /v2/facts/p/e/user_invites/1");
  EXPECT_EQ(server.only_request().body,
            R"({"email":"a@example.com","first_name":"Anna","key":null,"last_name":null,)"
            R"("resource_instance_id":null,"role_id":"r","status":"pending","tenant_id":"t"})");
}

TEST_F(UserInvitesServiceTest, UpdateSendsNothingWhileAFieldIsNotNamed) {
  UserInviteUpdate changes = complete_changes();
  changes.key.reset();
  EXPECT_THROW(client.user_invites().update("1", changes), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UserInvitesServiceTest, ABlankObjectDoesNotBecomeARoleInTheTenant) {
  UserInviteCreate invite("a@example.com", "r", "t", UserInviteStatus::pending);
  invite.resource_instance_id = "";
  UserInviteUpdate changes = complete_changes();
  changes.resource_instance_id = " ";
  EXPECT_THAT([&] { client.user_invites().create(invite); },
              ThrowsMessage<std::invalid_argument>(
                  "UserInviteCreate.resource_instance_id is blank. Give it a value, or leave it "
                  "out"));
  EXPECT_THAT([&] { client.user_invites().update("1", changes); },
              ThrowsMessage<std::invalid_argument>(
                  "UserInviteUpdate.resource_instance_id is blank. Give it a value, or nullptr to "
                  "clear it"));
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(UserInvitesServiceTest, ApproveReturnsTheUser) {
  server.then(200, user_json);
  const UserRead user =
      client.user_invites().approve("1", UserInviteApprove("a@example.com", "anna"));
  EXPECT_EQ(user.key, "anna");
  EXPECT_EQ(server.only_request().line, "POST /v2/facts/p/e/user_invites/1/approve");
  EXPECT_EQ(server.only_request().body,
            R"({"attributes":null,"email":"a@example.com","key":"anna"})");
}

TEST_F(UserInvitesServiceTest, ARefusedApprovalKeepsTheTextOfTheApiInTheDetails) {
  server.then(400, R"({"detail": "This invite is for bob@example.com"})");
  try {
    client.user_invites().approve("1", UserInviteApprove("a@example.com", "anna"));
    FAIL() << "nothing was thrown";
  } catch (const ApiError& error) {
    EXPECT_THAT(error.what(), AllOf(HasSubstr("approve_user_invite"), HasSubstr("status 400"),
                                    Not(HasSubstr("bob@example.com"))));
    EXPECT_EQ(error.details().detail, "This invite is for bob@example.com");
  }
}

TEST_F(UserInvitesServiceTest, AsksTheApiAlsoWithFactsThroughThePdp) {
  const StubServer pdp;
  ClientOptions settings = options(server);
  settings.pdp_url = pdp.url();
  settings.facts_via_pdp = true;
  server.then(204, "");
  Client(settings).user_invites().remove("1");
  EXPECT_EQ(server.only_request().line, "DELETE /v2/facts/p/e/user_invites/1");
  EXPECT_THAT(pdp.requests(), IsEmpty());
}

TEST_F(UserInvitesServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const UserInvitesService invites = client.user_invites();
  client.close();
  UserInviteListOptions options;
  options.role = " ";
  UserInviteUpdate changes = complete_changes();
  changes.first_name.reset();
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(invites.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(invites.all(options)); }, is_closed);
  EXPECT_THAT([&] { invites.update("1", changes); }, is_closed);
  const UserInviteCreate invite("a@example.com", "r", "", UserInviteStatus::pending);
  EXPECT_THAT([&] { invites.create(invite); }, is_closed);
}

}  // namespace
}  // namespace permit::test
