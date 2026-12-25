#include <permit/services/role_assignments.h>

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

using RoleAssignmentsServiceTest = ServiceTest;

constexpr const char* assignment_json = R"({
  "user": "anna", "role": "admin", "tenant": "acme", "id": "1", "user_id": "2", "role_id": "3",
  "tenant_id": "4", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z"
})";

/// The assignment that only adds a user to a tenant.
RoleAssignmentCreate membership() {
  RoleAssignmentCreate member("__role_tenant_association", "anna");
  member.tenant = "acme";
  return member;
}

TEST_F(RoleAssignmentsServiceTest, OnlyListAsksForTheTotalCount) {
  server.always(200, R"({"data": []})");
  RoleAssignmentListOptions options;
  options.include_total_count = true;
  const RoleAssignmentsService assignments = client.role_assignments();
  static_cast<void>(assignments.list(options));
  static_cast<void>(assignments.all(options).begin());
  static_cast<void>(assignments.list_detailed(options));
  static_cast<void>(assignments.all_detailed(options).begin());

  const std::string path = "GET /v2/facts/p/e/role_assignments";
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, path + "?include_total_count=true&page=1"),
                          Field(&Received::line, path + "?page=1&per_page=1000"),
                          Field(&Received::line, path + "/detailed?page=1"),
                          Field(&Received::line, path + "/detailed?page=1&per_page=1000")));
}

// A program that looked for users and found none must not get the assignments of everyone.
TEST_F(RoleAssignmentsServiceTest, TheIteratorsRefuseAnEmptyFilterBeforeTheLoop) {
  RoleAssignmentListOptions options;
  options.users = std::vector<std::string>{};
  const RoleAssignmentsService assignments = client.role_assignments();
  EXPECT_THROW(static_cast<void>(assignments.all(options)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(assignments.all_detailed(options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(RoleAssignmentsServiceTest, EmptyBracesTakeAFilterAway) {
  server.then(200, "[]");
  RoleAssignmentListOptions options;
  options.users = {"anna", "bob"};
  options.users = {};
  EXPECT_THAT(client.role_assignments().list(options).items, IsEmpty());
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/role_assignments?page=1");
}

// The API answers 409 while it is still at work on the first request.
TEST_F(RoleAssignmentsServiceTest, AssignIsSentAgainWhileTheFirstRequestStillRuns) {
  server.then_drop().then(409).then(200, assignment_json);
  const RoleAssignmentCreate admin("admin", "anna");
  EXPECT_EQ(client.role_assignments().assign(admin).role, "admin");
  EXPECT_THAT(server.requests(), SizeIs(3));
}

// The API answers 409 the second time, so the caller would see a conflict with their own call.
TEST_F(RoleAssignmentsServiceTest, AssignAddsAUserToATenantOnlyOnce) {
  server.then(503);
  EXPECT_THROW(client.role_assignments().assign(membership()), ServerError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(RoleAssignmentsServiceTest, BulkAssignIsSentAgainWithEveryRole) {
  server.then(503).then(200, R"({"assignments_created": 1})");
  EXPECT_EQ(client.role_assignments().bulk_assign({membership()}).assignments_created, 1);
  EXPECT_THAT(server.requests(), SizeIs(2));
}

TEST_F(RoleAssignmentsServiceTest, BulkAssignAlwaysSaysWhatHappensToAMissingUser) {
  server.always(200, R"({"assignments_created": 0})");
  const RoleAssignmentsService assignments = client.role_assignments();
  assignments.bulk_assign({membership()});
  assignments.bulk_assign({membership()}, MissingUserPolicy::ignore);
  assignments.bulk_assign({membership()}, MissingUserPolicy::create);

  const std::string path = "POST /v2/facts/p/e/role_assignments/bulk?missing_user_policy=";
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::line, path + "fail"),
                                             Field(&Received::line, path + "ignore"),
                                             Field(&Received::line, path + "create")));
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(RoleAssignmentsServiceTest, TheApiRefusesABulkCallWithoutAssignments) {
  const std::string refusal = R"({"detail": "No operations requested"})";
  server.then(400, refusal).then(400, refusal);
  const RoleAssignmentsService assignments = client.role_assignments();
  const auto is_refused = Throws<ApiError>(Property(&ApiError::status, 400));
  EXPECT_THAT([&] { assignments.bulk_assign({}); }, is_refused);
  EXPECT_THAT([&] { assignments.bulk_unassign({}); }, is_refused);
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::body, "[]"), Field(&Received::body, "[]")));
}

TEST_F(RoleAssignmentsServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.role_assignments().wait_for_sync(wait)), std::logic_error);
}

TEST_F(RoleAssignmentsServiceTest, ABlankTenantOrObjectIsNotSent) {
  const RoleAssignmentsService assignments = client.role_assignments();
  RoleAssignmentCreate in_a_tenant("admin", "anna");
  in_a_tenant.tenant = "";
  RoleAssignmentCreate on_an_object("editor", "anna");
  on_an_object.resource_instance = " ";
  const RoleAssignmentRemove removal("admin", "anna", "\t");
  const auto refuses = [](const std::string& field, const std::string& what_to_do) {
    return ThrowsMessage<std::invalid_argument>(field + " is blank. Give it a value" + what_to_do);
  };
  EXPECT_THAT([&] { assignments.assign(in_a_tenant); },
              refuses("RoleAssignmentCreate.tenant", ", or leave it out"));
  EXPECT_THAT([&] { assignments.bulk_assign({membership(), on_an_object}); },
              refuses("RoleAssignmentCreate.resource_instance", ", or leave it out"));
  EXPECT_THAT([&] { assignments.unassign(removal); }, refuses("RoleAssignmentRemove.tenant", ""));
  EXPECT_THAT([&] { assignments.bulk_unassign({removal}); },
              refuses("RoleAssignmentRemove.tenant", ""));
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(RoleAssignmentsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const RoleAssignmentsService assignments = client.role_assignments();
  client.close();
  RoleAssignmentListOptions options;
  options.tenants = std::vector<std::string>{};
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(assignments.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(assignments.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(assignments.list_detailed(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(assignments.all_detailed(options)); }, is_closed);
  EXPECT_THAT([&] { assignments.bulk_assign({membership()}, MissingUserPolicy("\xff")); },
              is_closed);
  RoleAssignmentCreate assignment = membership();
  assignment.tenant = "";
  const RoleAssignmentRemove removal("admin", "anna", "");
  EXPECT_THAT([&] { assignments.assign(assignment); }, is_closed);
  EXPECT_THAT([&] { assignments.unassign(removal); }, is_closed);
  EXPECT_THAT([&] { assignments.bulk_unassign({removal}); }, is_closed);
}

}  // namespace
}  // namespace permit::test
