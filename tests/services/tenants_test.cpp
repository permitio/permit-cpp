#include <permit/services/tenants.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::Property;
using testing::Throws;
using testing::ThrowsMessage;

using TenantsServiceTest = ServiceTest;

constexpr const char* tenant_json = R"({
  "key": "a|b", "name": "Acme", "id": "1", "organization_id": "o", "project_id": "p",
  "environment_id": "e", "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z",
  "last_action_at": "2026-01-01T00:00:00Z"
})";

TEST_F(TenantsServiceTest, AllRefusesABadAttributeBeforeTheLoop) {
  TenantListOptions options;
  options.attributes = {{"tier", nullptr}};
  EXPECT_THROW(static_cast<void>(client.tenants().all(options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(TenantsServiceTest, ABlankSearchThrowsBeforeTheLoop) {
  TenantListOptions options;
  options.search = " ";
  TenantUserListOptions of_users;
  of_users.search = "";
  EXPECT_THROW(static_cast<void>(client.tenants().all(options)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(client.tenants().all_tenant_users("acme", of_users)),
               std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(TenantsServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, tenant_json);
  TenantUpdate changes;
  changes.name = "Acme";
  changes.description = nullptr;
  client.tenants().update("a|b", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/facts/p/e/tenants/a%7Cb");
  EXPECT_EQ(server.only_request().body, R"({"description":null,"name":"Acme"})");
}

TEST_F(TenantsServiceTest, AnEmptyRoleListsTheUsersWithoutOne) {
  server.then(200, R"({"data": []})");
  TenantUserListOptions options;
  options.role = "";
  EXPECT_THAT(client.tenants().list_tenant_users("a|b", options).items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/tenants/a%7Cb/users?role=&page=1");
}

TEST_F(TenantsServiceTest, ALoopOverTheUsersOfABlankTenantSendsNothing) {
  const Paged<UserRead> users = client.tenants().all_tenant_users(" ");
  EXPECT_THROW(static_cast<void>(users.begin()), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(TenantsServiceTest, TheApiRefusesABulkCallWithoutTenants) {
  const std::string refusal = R"({"detail": "No operations requested"})";
  server.then(400, refusal).then(400, refusal);
  const TenantsService tenants = client.tenants();
  const auto is_refused = Throws<ApiError>(Property(&ApiError::status, 400));
  EXPECT_THAT([&] { tenants.bulk_create({}); }, is_refused);
  EXPECT_THAT([&] { tenants.bulk_delete({}); }, is_refused);
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::body, R"({"operations":[]})"),
                                             Field(&Received::body, R"({"idents":[]})")));
}

TEST_F(TenantsServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.tenants().wait_for_sync(wait)), std::logic_error);
}

TEST_F(TenantsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const TenantsService tenants = client.tenants();
  client.close();
  TenantListOptions options;
  options.attributes = {{"tier", nullptr}};
  TenantUserListOptions of_users;
  of_users.role = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(tenants.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tenants.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tenants.list_tenant_users("acme", of_users)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tenants.all_tenant_users("acme", of_users)); }, is_closed);
  UserRoleCreate role("admin");
  role.tenant = "";
  UserCreate user("anna");
  user.role_assignments = {role};
  EXPECT_THAT([&] { tenants.add_user("acme", user); }, is_closed);
}

}  // namespace
}  // namespace permit::test
