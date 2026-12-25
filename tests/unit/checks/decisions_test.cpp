// The replies and the statuses of docs/decisions.md, for the checks of the client. Each row of its
// tables is a test here, or in tests/services/auth_zen_test.cpp.
#include <permit/client.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <initializer_list>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::AllOf;
using testing::ElementsAre;
using testing::Field;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Optional;
using testing::Pair;
using testing::Property;
using testing::SizeIs;
using testing::Throws;
using testing::ThrowsMessage;

using Ask = void (*)(const Client& client);

void check(const Client& client) {
  static_cast<void>(client.check("john", "read", "document:readme"));
}
void check_url(const Client& client) {
  static_cast<void>(client.check_url("john", "GET", "https://example.com/a", "acme"));
}
void bulk_check(const Client& client) {
  static_cast<void>(
      client.bulk_check({{"john", "read", "document:a"}, {"john", "read", "document:b"}}));
}
void filter_objects(const Client& client) {
  const std::vector<std::string> objects{"document:a", "document:b"};
  static_cast<void>(client.filter_objects(
      "john", "read", objects, [](const std::string& object) { return Resource(object); }));
}
void check_in_all_tenants(const Client& client) {
  static_cast<void>(client.check_in_all_tenants("john", "read", "document:readme"));
}
void get_user_tenants(const Client& client) { static_cast<void>(client.get_user_tenants("john")); }
void get_user_permissions(const Client& client) {
  static_cast<void>(client.get_user_permissions(UserPermissionsQuery("john")));
}
void get_authorized_users(const Client& client) {
  static_cast<void>(client.get_authorized_users("read", "document:readme"));
}
void get_local_role_assignments(const Client& client) {
  static_cast<void>(client.get_local_role_assignments());
}

class DecisionsTest : public ServiceTest {
 protected:
  /// Fails unless the call throws for each of these replies with status 200.
  void expect_refused(Ask ask, std::initializer_list<const char*> replies) {
    for (const char* const reply : replies) {
      SCOPED_TRACE(reply);
      server.then(200, reply);
      EXPECT_THROW(ask(client), UnexpectedResponseError);
    }
  }
};

// check and check_url

TEST_F(DecisionsTest, OnlyTrueInAllowAllows) {
  const char* const allowed = R"({"allow": true, "result": false, "debug": {"allow": false}})";
  server.then(200, allowed).then(200, allowed);
  EXPECT_TRUE(client.check("john", "read", "document:readme"));
  EXPECT_TRUE(client.check_url("john", "GET", "https://example.com/a", "acme"));
}

TEST_F(DecisionsTest, FalseInAllowDenies) {
  const char* const denied = R"({"allow": false, "result": true, "query": {"allow": true}})";
  server.then(200, denied).then(200, denied);
  EXPECT_FALSE(client.check("john", "read", "document:readme"));
  EXPECT_FALSE(client.check_url("john", "GET", "https://example.com/a", "acme"));
}

TEST_F(DecisionsTest, AnotherValueInAllowIsNoDecision) {
  for (const Ask ask : {check, check_url}) {
    expect_refused(ask, {"{}", R"({"allow": null})", R"({"allow": "true"})", R"({"allow": 1})",
                         R"({"allow": 0})", R"({"allow": {}})", R"({"allow": []})"});
  }
}

TEST_F(DecisionsTest, AllowInAnotherPlaceIsNoDecision) {
  for (const Ask ask : {check, check_url}) {
    expect_refused(ask,
                   {R"({"result": true})", R"({"result": {"allow": true}})", R"({"Allow": true})",
                    R"({"allow": true, "allow": true})", R"([{"allow": true}])", "true"});
  }
}

TEST_F(DecisionsTest, TheErrorNamesTheFieldAndThePdp) {
  server.then(200, R"({"allow": "true"})");
  EXPECT_THAT([&] { check(client); },
              ThrowsMessage<UnexpectedResponseError>(
                  "check: unexpected reply with status 200 from the PDP at " + server.url() +
                  ": Decision.allow must be true or false"));
}

// bulk_check and filter_objects

TEST_F(DecisionsTest, ABulkCheckKeepsTheOrder) {
  server.then(200, R"({"allow": [{"allow": true, "result": false}, {"allow": false}]})");
  EXPECT_THAT(client.bulk_check({{"john", "read", "document:a"}, {"john", "read", "document:b"}}),
              ElementsAre(Field(&Decision::allowed, true), Field(&Decision::allowed, false)));
}

TEST_F(DecisionsTest, FilterObjectsKeepsWhatIsAllowed) {
  server.then(200, R"({"allow": [{"allow": true}, {"allow": false}, {"allow": true}]})");
  const std::vector<int> numbers{3, 1, 2};
  EXPECT_THAT(client.filter_objects(
                  "john", "read", numbers,
                  [](int number) { return Resource("document", std::to_string(number)); }),
              ElementsAre(3, 2));
}

TEST_F(DecisionsTest, AnotherNumberOfDecisionsThanChecksIsNoAnswer) {
  for (const Ask ask : {bulk_check, filter_objects}) {
    expect_refused(ask, {R"({"allow": []})", R"({"allow": [{"allow": true}]})",
                         R"({"allow": [{"allow": true}, {"allow": true}, {"allow": true}]})"});
  }
}

TEST_F(DecisionsTest, OneBadDecisionFailsTheBulkCheck) {
  for (const Ask ask : {bulk_check, filter_objects}) {
    expect_refused(ask, {R"({"allow": [{"allow": true}, {"allow": "true"}]})",
                         R"({"allow": [{"allow": true}, {"result": true}]})",
                         R"({"allow": [{"allow": true}, null]})", R"({"allow": [true, true]})"});
  }
}

TEST_F(DecisionsTest, ABulkCheckNeedsAList) {
  for (const Ask ask : {bulk_check, filter_objects}) {
    expect_refused(ask, {"{}", R"({"allow": true})", R"({"allow": null})",
                         R"({"result": [{"allow": true}, {"allow": true}]})",
                         R"([{"allow": true}, {"allow": true}])"});
  }
}

TEST_F(DecisionsTest, TheErrorCountsTheDecisions) {
  server.then(200, R"({"allow": [{"allow": true}]})").then(200, R"({"allow": []})");
  EXPECT_THAT([&] { bulk_check(client); },
              ThrowsMessage<UnexpectedResponseError>(
                  AllOf(HasSubstr("the reply has 1 decisions for 2 checks. If you run the PDP "
                                  "yourself, check its version and its logs"),
                        Not(HasSubstr("0.9.0")))));
  EXPECT_THAT([&] { bulk_check(client); },
              ThrowsMessage<UnexpectedResponseError>(
                  HasSubstr("the reply has 0 decisions for 2 checks. If you run the PDP yourself, "
                            "check its version and its logs. A container older than 0.9.0 gives "
                            "none until its policy is loaded")));
}

TEST_F(DecisionsTest, NoChecksSendNothing) {
  EXPECT_THAT(client.bulk_check({}), IsEmpty());
  EXPECT_THAT(client.filter_objects("john", "read", std::vector<std::string>(),
                                    [](const std::string& object) { return Resource(object); }),
              IsEmpty());
  EXPECT_THAT(server.requests(), IsEmpty());
}

// check_in_all_tenants

TEST_F(DecisionsTest, TheTenantsThatAllowKeepTheirOrder) {
  server.then(200, R"({"allowed_tenants": [
      {"allow": true, "tenant": {"key": "b", "attributes": {"tier": 1}}, "result": false},
      {"allow": false, "tenant": {"key": "denied"}, "result": true},
      {"allow": true, "tenant": {"key": "a", "attributes": null}}]})");
  const std::vector<TenantDetails> tenants =
      client.check_in_all_tenants("john", "read", "document:readme");
  EXPECT_THAT(
      tenants,
      ElementsAre(
          AllOf(Field(&TenantDetails::key, "b"),
                Field(&TenantDetails::attributes, ElementsAre(Pair("tier", Json(1))))),
          AllOf(Field(&TenantDetails::key, "a"), Field(&TenantDetails::attributes, IsEmpty()))));
}

TEST_F(DecisionsTest, NoTenantAllows) {
  server.then(200, R"({"allowed_tenants": []})");
  EXPECT_THAT(client.check_in_all_tenants("john", "read", "document:readme"), IsEmpty());
}

TEST_F(DecisionsTest, OneBadTenantFailsTheCall) {
  expect_refused(check_in_all_tenants,
                 {R"({"allowed_tenants": [{"allow": "true", "tenant": {"key": "a"}}]})",
                  R"({"allowed_tenants": [{"tenant": {"key": "a"}}]})",
                  R"({"allowed_tenants": [{"allow": true}]})",
                  R"({"allowed_tenants": [{"allow": true, "tenant": {}}]})",
                  R"({"allowed_tenants": [{"allow": false}]})",
                  R"({"allowed_tenants": [{"allow": false, "tenant": {}}]})",
                  R"({"allowed_tenants": [{"allow": true, "tenant": {"key": "a"}}, null]})"});
}

TEST_F(DecisionsTest, TheTenantsMustBeAList) {
  expect_refused(check_in_all_tenants, {"{}", "[]", R"({"allowed_tenants": null})",
                                        R"({"allowed_tenants": {}})", R"({"allow": true})"});
}

// get_user_tenants

TEST_F(DecisionsTest, TheTenantsOfAUserKeepTheirOrder) {
  server.then(200, R"([{"key": "b", "attributes": {"tier": 1}}, {"key": "a"}])").then(200, "[]");
  const std::vector<TenantDetails> tenants = client.get_user_tenants("john");
  EXPECT_THAT(tenants,
              ElementsAre(Field(&TenantDetails::key, "b"), Field(&TenantDetails::key, "a")));
  EXPECT_EQ(tenants.at(0).attributes.at("tier"), Json(1));
  EXPECT_THAT(client.get_user_tenants("john"), IsEmpty());
}

TEST_F(DecisionsTest, ATenantNeedsAKey) {
  expect_refused(get_user_tenants,
                 {"{}", "[{}]", "[null]", R"(["a"])", R"([{"key": null}])", R"([{"key": 1}])",
                  R"([{"key": "a", "attributes": []}])", R"({"tenants": [{"key": "a"}]})"});
}

// get_user_permissions

TEST_F(DecisionsTest, ThePermissionsAreByObject) {
  server
      .then(200, R"({
          "__tenant:acme": {"permissions": ["document:read"], "roles": ["viewer"],
                            "tenant": {"key": "acme"}},
          "document:a": {"permissions": [], "roles": null, "tenant": null,
                         "resource": {"type": "document", "key": "a", "attributes": {"x": 1}}}})")
      .then(200, "{}");
  const UserPermissionsQuery query("john");
  const std::map<std::string, ObjectPermissions> found = client.get_user_permissions(query);
  ASSERT_THAT(found, SizeIs(2));
  const ObjectPermissions& in_tenant = found.at("__tenant:acme");
  EXPECT_THAT(in_tenant.permissions, ElementsAre("document:read"));
  EXPECT_THAT(in_tenant.roles, ElementsAre("viewer"));
  EXPECT_THAT(in_tenant.tenant, Optional(Field(&TenantDetails::key, "acme")));
  EXPECT_FALSE(in_tenant.resource);
  const ObjectPermissions& on_object = found.at("document:a");
  EXPECT_THAT(on_object.permissions, IsEmpty());
  EXPECT_THAT(on_object.roles, IsEmpty());
  EXPECT_FALSE(on_object.tenant);
  EXPECT_THAT(on_object.resource, Optional(AllOf(Field(&ResourceDetails::type, "document"),
                                                 Field(&ResourceDetails::key, "a"),
                                                 Field(&ResourceDetails::attributes, SizeIs(1)))));
  EXPECT_THAT(client.get_user_permissions(query), IsEmpty());
}

TEST_F(DecisionsTest, OneBadObjectFailsThePermissions) {
  expect_refused(get_user_permissions,
                 {R"({"a": {}})", R"({"a": null})", R"({"a": {"permissions": null}})",
                  R"({"a": {"permissions": "document:read"}})", R"({"a": {"permissions": [1]}})",
                  R"({"a": {"permissions": [], "tenant": {}}})",
                  R"({"a": {"permissions": [], "resource": {"key": "a"}}})"});
}

TEST_F(DecisionsTest, ThePermissionsMustBeAnObject) {
  expect_refused(get_user_permissions,
                 {"[]", "true", R"({"a": {"permissions": []}, "a": {"permissions": []}})",
                  R"({"permissions": {"a": {"permissions": []}}})"});
}

// get_authorized_users

TEST_F(DecisionsTest, TheAuthorizedUsersHaveAnAssignment) {
  server
      .then(200, R"({"resource": "document:readme", "tenant": "acme", "users": {
          "john": [{"user": "john", "tenant": "acme", "resource": "document:readme",
                    "role": "document#viewer"}],
          "nobody": []}})")
      .then(200, R"({"resource": "document:readme", "tenant": "acme", "users": {}})");
  const AuthorizedUsers found = client.get_authorized_users("read", "document:readme");
  EXPECT_EQ(found.resource, "document:readme");
  EXPECT_EQ(found.tenant, "acme");
  ASSERT_THAT(found.users, ElementsAre(Pair("john", SizeIs(1))));
  const AuthorizedUserAssignment& assignment = found.users.at("john").front();
  EXPECT_EQ(assignment.user, "john");
  EXPECT_EQ(assignment.tenant, "acme");
  EXPECT_EQ(assignment.resource, "document:readme");
  EXPECT_EQ(assignment.role, "document#viewer");
  EXPECT_THAT(client.get_authorized_users("read", "document:readme").users, IsEmpty());
}

TEST_F(DecisionsTest, AMissingFieldFailsTheAuthorizedUsers) {
  expect_refused(
      get_authorized_users,
      {"{}", R"({"resource": "document:*", "tenant": "acme"})",
       R"({"resource": "document:*", "users": {}})", R"({"tenant": "acme", "users": {}})",
       R"({"resource": "document:*", "tenant": "acme", "users": []})",
       R"({"resource": "document:*", "tenant": "acme", "users": {"john": null}})",
       R"({"resource": "document:*", "tenant": "acme", "users": {"john": [
           {"tenant": "acme", "resource": "document:*", "role": "viewer"}]}})",
       R"({"resource": "document:*", "tenant": "acme", "users": {"john": [
           {"user": "john", "resource": "document:*", "role": "viewer"}]}})",
       R"({"resource": "document:*", "tenant": "acme", "users": {"john": [
           {"user": "john", "tenant": "acme", "role": "viewer"}]}})",
       R"({"resource": "document:*", "tenant": "acme", "users": {"john": [
           {"user": "john", "tenant": "acme", "resource": "document:*"}]}})"});
}

// get_local_role_assignments

TEST_F(DecisionsTest, TheLocalRoleAssignmentsAreAPageOrAList) {
  const char* const list = R"([{"user": "john", "role": "editor", "tenant": "acme"},
      {"user": "john", "role": "editor", "tenant": "acme", "resource_instance": "document:a"}])";
  server.then(200, list).then(200, std::string(R"({"data": )") + list + "}");
  for (int i = 0; i < 2; ++i) {
    EXPECT_THAT(client.get_local_role_assignments().items,
                ElementsAre(LocalRoleAssignment{"john", "editor", "acme", {}},
                            LocalRoleAssignment{"john", "editor", "acme", "document:a"}));
  }
}

TEST_F(DecisionsTest, ALocalRoleAssignmentNeedsUserRoleAndTenant) {
  expect_refused(
      get_local_role_assignments,
      {"{}", "[null]", R"([{"role": "editor", "tenant": "acme"}])",
       R"([{"user": "john", "tenant": "acme"}])", R"([{"user": "john", "role": "editor"}])"});
}

/// Every call to the PDP that Client has itself, with a reply that it accepts.
struct PdpCall {
  const char* name;
  Ask ask;
  const char* reply;
};

class PdpCallTest : public ServiceTest, public testing::WithParamInterface<PdpCall> {};

TEST_P(PdpCallTest, ABodyThatIsNoReplyThrows) {
  const std::string good = GetParam().reply;
  const std::vector<std::string> bodies{
      "", " ", "null", "<html>OK</html>", good.substr(0, good.size() - 1), good + "x", good + good};
  for (const std::string& body : bodies) {
    SCOPED_TRACE(body);
    server.then(200, body);
    EXPECT_THROW(GetParam().ask(client), UnexpectedResponseError);
  }
}

TEST_P(PdpCallTest, AStatusThatIsNoAnswerIsSentOnce) {
  const auto is = [](int status) { return Property(&ApiError::status, status); };
  const auto ask = [&] { GetParam().ask(client); };
  const std::string body = GetParam().reply;
  server.then(401, body).then(403, body).then(404, body).then(422, body).then(400, body);
  EXPECT_THAT(ask, Throws<UnauthorizedError>(is(401)));
  EXPECT_THAT(ask, Throws<ForbiddenError>(is(403)));
  EXPECT_THAT(ask, Throws<NotFoundError>(is(404)));
  EXPECT_THAT(ask, Throws<ValidationError>(is(422)));
  EXPECT_THAT(ask, Throws<ApiError>(is(400)));
  EXPECT_THAT(server.requests(), SizeIs(5));
}

TEST_P(PdpCallTest, ARedirectIsNotFollowed) {
  server.then(302, GetParam().reply, {{"Location", server.url()}});
  EXPECT_THROW(GetParam().ask(client), UnexpectedResponseError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_P(PdpCallTest, AFailureThatCanEndIsSentAgain) {
  server.then(429).then(503).then_drop().then(200, GetParam().reply);
  GetParam().ask(client);
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(4));
  EXPECT_EQ(sent.at(3).line, sent.at(0).line);
  EXPECT_EQ(sent.at(3).body, sent.at(0).body);
}

TEST_P(PdpCallTest, AFailureThatStaysThrows) {
  ClientOptions once = options(server);
  once.retry.max_retries = 0;
  const Client own(once);
  for (const int status : {500, 502, 503, 504}) {
    server.then(status, GetParam().reply);
    EXPECT_THAT([&] { GetParam().ask(own); },
                Throws<ServerError>(Property(&ApiError::status, status)));
  }
  server.then(429, GetParam().reply).then_drop();
  EXPECT_THROW(GetParam().ask(own), RateLimitError);
  EXPECT_THROW(GetParam().ask(own), ConnectionError);
}

TEST_P(PdpCallTest, NoCompleteReplyInTimeThrows) {
  server.then_stall();
  EXPECT_THROW(GetParam().ask(client.with_timeout(std::chrono::milliseconds(50))), TimeoutError);
}

TEST_P(PdpCallTest, AClosedClientSendsNothing) {
  client.close();
  EXPECT_THAT([&] { GetParam().ask(client); },
              ThrowsMessage<std::logic_error>("the client is closed"));
  EXPECT_THAT(server.requests(), IsEmpty());
}

INSTANTIATE_TEST_SUITE_P(
    Client, PdpCallTest,
    testing::Values(
        PdpCall{"Check", check, R"({"allow": true})"},
        PdpCall{"CheckUrl", check_url, R"({"allow": true})"},
        PdpCall{"BulkCheck", bulk_check, R"({"allow": [{"allow": true}, {"allow": true}]})"},
        PdpCall{"FilterObjects", filter_objects,
                R"({"allow": [{"allow": true}, {"allow": true}]})"},
        PdpCall{"CheckInAllTenants", check_in_all_tenants, R"({"allowed_tenants": []})"},
        PdpCall{"GetUserTenants", get_user_tenants, "[]"},
        PdpCall{"GetUserPermissions", get_user_permissions, "{}"},
        PdpCall{"GetAuthorizedUsers", get_authorized_users,
                R"({"resource": "document:*", "tenant": "acme", "users": {}})"},
        PdpCall{"GetLocalRoleAssignments", get_local_role_assignments, "[]"}),
    [](const auto& test) { return test.param.name; });

TEST_F(DecisionsTest, TheErrorSaysThatOnlyTheContainerHasACall) {
  const std::string hint = "Only the PDP container has this operation, not the cloud PDP";
  for (const Ask ask : {check_url, get_local_role_assignments, check_in_all_tenants}) {
    server.then(404, "").then(405).then(501);
    EXPECT_THAT([&] { ask(client); }, ThrowsMessage<NotFoundError>(HasSubstr(hint)));
    EXPECT_THAT([&] { ask(client); }, ThrowsMessage<ApiError>(HasSubstr(hint)));
    EXPECT_THAT([&] { ask(client); }, ThrowsMessage<ServerError>(HasSubstr(hint)));
  }
  server.then(404, "").then(404, "");
  EXPECT_THAT([&] { check_in_all_tenants(client); },
              ThrowsMessage<NotFoundError>(HasSubstr("get_user_permissions")));
  EXPECT_THAT([&] { check(client); }, ThrowsMessage<NotFoundError>(Not(HasSubstr(hint))));
}

TEST_F(DecisionsTest, AClosedClientRefusesAnEmptyBulkCheck) {
  client.close();
  EXPECT_THAT([&] { static_cast<void>(client.bulk_check({})); },
              ThrowsMessage<std::logic_error>("the client is closed"));
}

TEST_F(DecisionsTest, AClosedClientDoesNotLookAtTheArguments) {
  client.close();
  LocalRoleAssignmentListOptions options;
  options.user = " ";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(client.check("", "read", "document")); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(client.get_local_role_assignments(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(client.get_all_local_role_assignments(options)); },
              is_closed);

  const auto resource_of = [](int) -> Resource { throw std::runtime_error("it was called"); };
  EXPECT_THAT(
      [&] {
        static_cast<void>(client.filter_objects("john", "read", std::vector<int>{1}, resource_of));
      },
      is_closed);
}

}  // namespace
}  // namespace permit::test
