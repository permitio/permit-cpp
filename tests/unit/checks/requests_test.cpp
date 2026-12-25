// The requests of docs/decisions.md, for the checks of the client.
#include <permit/client.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::SizeIs;
using testing::StartsWith;
using testing::ThrowsMessage;

constexpr const char* allowed = R"({"allow": true})";
constexpr const char* invalid = "a\xFFz";

/// A user with every field.
User whole_user() {
  User user = "john";
  user.first_name = "John";
  user.last_name = "Doe";
  user.email = "john@example.com";
  user.attributes = {{"level", 3}, {"none", nullptr}};
  return user;
}

/// An object with every field.
Resource whole_resource() {
  Resource resource("document", "a:b");
  resource.tenant = "acme";
  resource.attributes = {{"secret", false}};
  resource.context = {{"zone", "eu"}};
  return resource;
}

class RequestsTest : public ServiceTest {
 protected:
  /// Returns a client that has these settings, and else those of `client`.
  Client client_with(std::optional<std::string> default_tenant, JsonObject context = {}) {
    ClientOptions own = options(server);
    own.default_tenant = std::move(default_tenant);
    own.context = std::move(context);
    return Client(own);
  }

  /// Fails unless the call throws this error, and sends nothing.
  void expect_refused(const std::function<void()>& call, const std::string& message) const {
    EXPECT_THAT(call, ThrowsMessage<std::invalid_argument>(message));
    EXPECT_THAT(server.requests(), IsEmpty());
  }
};

// Bodies

TEST_F(RequestsTest, CheckSendsTheKeysAndTheDefaultTenant) {
  server.then(200, allowed);
  EXPECT_TRUE(client.check("john", "read", "document:readme"));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /allowed");
  EXPECT_EQ(sent.body,
            R"({"action":"read","resource":{"context":{"tenant":"default"},"key":"readme",)"
            R"("tenant":"default","type":"document"},"user":{"key":"john"}})");
}

TEST_F(RequestsTest, CheckSendsEveryField) {
  server.then(200, allowed);
  EXPECT_TRUE(client.check(whole_user(), "read", whole_resource(), {{"ip", "10.0.0.1"}}));
  EXPECT_EQ(server.only_request().body,
            R"({"action":"read","context":{"ip":"10.0.0.1"},)"
            R"("resource":{"attributes":{"secret":false},"context":{"tenant":"acme","zone":"eu"},)"
            R"("key":"a:b","tenant":"acme","type":"document"},)"
            R"("user":{"attributes":{"level":3,"none":null},"email":"john@example.com",)"
            R"("first_name":"John","key":"john","last_name":"Doe"}})");
}

TEST_F(RequestsTest, CheckOfATypeSendsNoKey) {
  server.then(200, allowed);
  EXPECT_TRUE(client.check("john", "create", "document"));
  EXPECT_THAT(server.only_request().body, Not(HasSubstr(R"("key":"document)")));
  EXPECT_THAT(
      server.only_request().body,
      HasSubstr(R"({"context":{"tenant":"default"},"tenant":"default","type":"document"})"));
}

TEST_F(RequestsTest, CheckUrlSendsTheRequestAndItsTenant) {
  server.then(200, allowed);
  EXPECT_TRUE(client.check_url("john", "GET", "https://example.com/a?b=c", "acme", {{"a", 1}}));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /allowed_url");
  EXPECT_EQ(sent.body, R"({"context":{"a":1},"http_method":"GET","tenant":"acme",)"
                       R"("url":"https://example.com/a?b=c","user":{"key":"john"}})");
}

TEST_F(RequestsTest, BulkCheckSendsAList) {
  server.then(200, R"({"allow": [{"allow": true}, {"allow": true}]})");
  static_cast<void>(client.bulk_check(
      {{"john", "read", whole_resource(), {{"a", 1}}}, {"jane", "write", "document"}}));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /allowed/bulk");
  EXPECT_EQ(sent.body,
            R"([{"action":"read","context":{"a":1},)"
            R"("resource":{"attributes":{"secret":false},"context":{"tenant":"acme","zone":"eu"},)"
            R"("key":"a:b","tenant":"acme","type":"document"},"user":{"key":"john"}},)"
            R"({"action":"write","resource":{"context":{"tenant":"default"},"tenant":"default",)"
            R"("type":"document"},"user":{"key":"jane"}}])");
}

TEST_F(RequestsTest, FilterObjectsMakesOneBulkCheck) {
  server.then(200, R"({"allow": [{"allow": true}, {"allow": true}]})");
  const std::vector<std::string> keys{"a", "b"};
  static_cast<void>(client.filter_objects(
      "john", "read", keys, [](const std::string& key) { return Resource("document", key); },
      {{"c", 1}}));
  const std::string start = R"({"action":"read","context":{"c":1},"resource":)"
                            R"({"context":{"tenant":"default"},"key":")";
  const std::string end = R"(","tenant":"default","type":"document"},"user":{"key":"john"}})";
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /allowed/bulk");
  EXPECT_EQ(sent.body, "[" + start + "a" + end + "," + start + "b" + end + "]");
}

TEST_F(RequestsTest, CheckInAllTenantsAddsNoTenantToTheContext) {
  server.then(200, R"({"allowed_tenants": []})").then(200, R"({"allowed_tenants": []})");
  static_cast<void>(client.check_in_all_tenants("john", "read", whole_resource()));
  static_cast<void>(client_with(std::nullopt).check_in_all_tenants("john", "read", "document:a"));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(2));
  EXPECT_EQ(sent.at(0).line, "POST /allowed/all-tenants");
  EXPECT_THAT(sent.at(0).body,
              HasSubstr(R"("context":{"zone":"eu"},"key":"a:b","tenant":"acme","type")"));
  EXPECT_EQ(sent.at(1).body,
            R"({"action":"read","resource":{"key":"a","type":"document"},"user":{"key":"john"}})");
}

TEST_F(RequestsTest, GetUserTenantsSendsTheUser) {
  server.then(200, "[]");
  static_cast<void>(client.get_user_tenants("john", {{"a", 1}}));
  EXPECT_EQ(server.only_request().line, "POST /user-tenants");
  EXPECT_EQ(server.only_request().body, R"({"context":{"a":1},"user":{"key":"john"}})");
}

TEST_F(RequestsTest, GetUserPermissionsSendsTheFiltersThatAreSet) {
  server.then(200, "{}").then(200, "{}");
  UserPermissionsQuery query("john");
  static_cast<void>(client.get_user_permissions(query));
  query.tenants = {"acme"};
  query.resources = {"document:a", "document:b"};
  query.resource_types = {"document", "__tenant"};
  query.context = {{"a", 1}};
  static_cast<void>(client.get_user_permissions(query));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(2));
  EXPECT_EQ(sent.at(0).line, "POST /user-permissions");
  EXPECT_EQ(sent.at(0).body, R"({"user":{"key":"john"}})");
  EXPECT_EQ(sent.at(1).body,
            R"({"context":{"a":1},"resource_types":["document","__tenant"],)"
            R"("resources":["document:a","document:b"],"tenants":["acme"],"user":{"key":"john"}})");
}

TEST_F(RequestsTest, GetAuthorizedUsersWritesTheResourceAsACheck) {
  server.then(200, R"({"resource": "document:*", "tenant": "default", "users": {}})");
  static_cast<void>(client.get_authorized_users("read", "document", {{"a", 1}}));
  EXPECT_EQ(server.only_request().line, "POST /authorized_users");
  EXPECT_EQ(server.only_request().body,
            R"({"action":"read","context":{"a":1},"resource":{"context":{"tenant":"default"},)"
            R"("tenant":"default","type":"document"}})");
}

TEST_F(RequestsTest, GetLocalRoleAssignmentsSendsTheFilters) {
  server.then(200, "[]")
      .then(200, R"([{"user": "u", "role": "r", "tenant": "t"}])")
      .then(200, "[]");
  LocalRoleAssignmentListOptions options;
  options.user = "john";
  options.role = "editor";
  options.tenant = "acme";
  options.resource = "document";
  options.resource_instance = "document:a";
  static_cast<void>(client.get_local_role_assignments(options));
  options.page = 2;
  for (const LocalRoleAssignment& each : client.get_all_local_role_assignments(options)) {
    EXPECT_EQ(each.user, "u");
  }
  const std::string start =
      "GET /local/role_assignments?user=john&role=editor&tenant=acme&resource=document"
      "&resource_instance=document%3Aa";
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(3));
  EXPECT_EQ(sent.at(0).line, start + "&page=1");
  EXPECT_EQ(sent.at(1).line, start + "&page=2&per_page=100");
  EXPECT_EQ(sent.at(2).line, start + "&page=3&per_page=100");
}

TEST_F(RequestsTest, EmptyObjectsAreLeftOut) {
  server.then(200, allowed);
  User user = "john";
  user.attributes = JsonObject();
  EXPECT_TRUE(client_with("acme", JsonObject()).check(user, "read", "document", JsonObject()));
  EXPECT_THAT(server.only_request().body, Not(HasSubstr("{}")));
}

// Tenants

TEST_F(RequestsTest, TheTenantOfAResourceWinsOverTheDefault) {
  server.then(200, allowed).then(200, allowed);
  const Client own = client_with("globex");
  Resource resource = "document:a";
  EXPECT_TRUE(own.check("john", "read", resource));
  resource.tenant = "acme";
  EXPECT_TRUE(own.check("john", "read", resource));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(2));
  EXPECT_THAT(sent.at(0).body, HasSubstr(R"("tenant":"globex","type")"));
  EXPECT_THAT(sent.at(1).body, HasSubstr(R"("tenant":"acme","type")"));
}

TEST_F(RequestsTest, ATenantInTheContextOfTheResourceStays) {
  server.then(200, allowed);
  Resource resource = "document:a";
  resource.context = {{"tenant", "other"}};
  EXPECT_TRUE(client.check("john", "read", resource));
  EXPECT_THAT(server.only_request().body,
              HasSubstr(R"("context":{"tenant":"other"},"key":"a","tenant":"default")"));
}

TEST_F(RequestsTest, AResourceWithoutATenantIsRefusedIfThereIsNoDefault) {
  const Client own = client_with(std::nullopt);
  Resource bare = "document:a";
  bare.context = {{"tenant", "acme"}};
  Resource in_tenant = "document:a";
  in_tenant.tenant = "acme";
  const std::string problem =
      ": the resource has no tenant, and the client has no default tenant. Set Resource::tenant";
  expect_refused([&] { static_cast<void>(own.check("john", "read", bare, {{"tenant", "acme"}})); },
                 "check" + problem);
  expect_refused([&] { static_cast<void>(own.get_authorized_users("read", bare)); },
                 "get_authorized_users" + problem);
  expect_refused(
      [&] {
        static_cast<void>(own.bulk_check(
            {{"john", "read", in_tenant}, {"john", "read", bare}, {"john", "read", in_tenant}}));
      },
      "bulk_check" + problem);
  expect_refused(
      [&] {
        static_cast<void>(own.filter_objects("john", "read", std::vector<Resource>{in_tenant, bare},
                                             [](const Resource& each) { return each; }));
      },
      "bulk_check" + problem);
}

// Contexts

TEST_F(RequestsTest, TheContextOfTheCallWinsAndObjectsAreMerged) {
  server.then(200, allowed);
  const Client own =
      client_with("acme", {{"a", 1},
                           {"b", 1},
                           {"n", 1},
                           {"o", JsonObject{{"x", 1}, {"y", JsonObject{{"deep", 1}}}}},
                           {"p", JsonObject()}});
  EXPECT_TRUE(own.check("john", "read", "document",
                        {{"b", 2},
                         {"n", nullptr},
                         {"o", JsonObject{{"y", JsonObject{{"deeper", 2}}}, {"z", 2}}},
                         {"p", 2}}));
  EXPECT_THAT(server.only_request().body,
              HasSubstr(R"("context":{"a":1,"b":2,"n":null,)"
                        R"("o":{"x":1,"y":{"deep":1,"deeper":2},"z":2},"p":2})"));
}

TEST_F(RequestsTest, EveryCallSendsTheContextOfTheClient) {
  const Client own = client_with("acme", {{"region", "eu"}});
  const std::string context = R"("context":{"region":"eu"})";
  server.then(200, allowed)
      .then(200, R"({"allow": [{"allow": true}, {"allow": true}]})")
      .then(200, R"({"allowed_tenants": []})")
      .then(200, "[]")
      .then(200, "{}")
      .then(200, R"({"resource": "document:*", "tenant": "acme", "users": {}})");
  static_cast<void>(own.check_url("john", "GET", "/a", "acme"));
  static_cast<void>(
      own.bulk_check({{"john", "read", "document", {{"a", 1}}}, {"john", "read", "document"}}));
  static_cast<void>(own.check_in_all_tenants("john", "read", "document"));
  static_cast<void>(own.get_user_tenants("john"));
  static_cast<void>(own.get_user_permissions(UserPermissionsQuery("john")));
  static_cast<void>(own.get_authorized_users("read", "document"));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(6));
  for (const Received& each : sent) EXPECT_THAT(each.body, HasSubstr(context));
  EXPECT_THAT(sent.at(1).body,
              StartsWith(R"([{"action":"read","context":{"a":1,"region":"eu"},"resource")"));
}

// Refused values

TEST_F(RequestsTest, ABlankValueIsRefused) {
  for (const char* const blank : {"", " ", "\t\n"}) {
    SCOPED_TRACE(blank);
    Resource without_type("document", "a");
    without_type.type = blank;
    const Resource without_key("document", blank);
    Resource without_tenant("document");
    without_tenant.tenant = blank;
    const auto check = [this](User user, const char* action, Resource resource) {
      return [this, user = std::move(user), action, resource = std::move(resource)] {
        static_cast<void>(client.check(user, action, resource));
      };
    };
    expect_refused(check(blank, "read", "document"), "check: user.key is blank");
    expect_refused(check("john", blank, "document"), "check: action is blank");
    expect_refused(check("john", "read", without_type), "check: resource.type is blank");
    expect_refused(check("john", "read", without_key), "check: resource.key is blank");
    expect_refused(check("john", "read", without_tenant), "check: resource.tenant is blank");
  }
}

TEST_F(RequestsTest, ABlankValueIsRefusedByEveryCall) {
  const Resource no_object = "document:";
  expect_refused(
      [&] { static_cast<void>(client.bulk_check({{"a", "b", "c"}, {"a", "b", no_object}})); },
      "bulk_check: resource.key is blank");
  expect_refused([&] { static_cast<void>(client.check_in_all_tenants("a", "b", no_object)); },
                 "check_in_all_tenants: resource.key is blank");
  expect_refused([&] { static_cast<void>(client.get_authorized_users("b", no_object)); },
                 "get_authorized_users: resource.key is blank");
  expect_refused([&] { static_cast<void>(client.get_authorized_users(" ", "document")); },
                 "get_authorized_users: action is blank");
  expect_refused([&] { static_cast<void>(client.get_user_tenants(" ")); },
                 "get_user_tenants: user.key is blank");
  expect_refused([&] { static_cast<void>(client.get_user_permissions(UserPermissionsQuery(" "))); },
                 "get_user_permissions: user.key is blank");
  expect_refused([&] { static_cast<void>(client.check_url(" ", "GET", "/a", "acme")); },
                 "check_url: user.key is blank");
  expect_refused([&] { static_cast<void>(client.check_url("john", " ", "/a", "acme")); },
                 "check_url: http_method is blank");
  expect_refused([&] { static_cast<void>(client.check_url("john", "GET", "", "acme")); },
                 "check_url: url is blank");
  expect_refused([&] { static_cast<void>(client.check_url("john", "GET", "/a", " ")); },
                 "check_url: tenant is blank");
}

TEST_F(RequestsTest, FilterObjectsRefusesABlankValueAlsoWithoutObjects) {
  const auto filter = [this](const char* user, const char* action) {
    return [this, user, action] {
      static_cast<void>(
          client.filter_objects(user, action, std::vector<std::string>(),
                                [](const std::string& object) { return Resource(object); }));
    };
  };
  expect_refused(filter(" ", "read"), "bulk_check: user.key is blank");
  expect_refused(filter("john", " "), "bulk_check: action is blank");
}

TEST_F(RequestsTest, ATypeWithAColonIsRefused) {
  expect_refused(
      [&] { static_cast<void>(client.check("john", "read", Resource("document:a", "b"))); },
      "check: resource.type has a colon, which the key of a type cannot have");
}

TEST_F(RequestsTest, AnEmptyFilterIsRefused) {
  using Texts = std::vector<std::string>;
  const auto ask = [this](const auto& change) {
    UserPermissionsQuery query("john");
    change(query);
    return [this, query] { static_cast<void>(client.get_user_permissions(query)); };
  };
  expect_refused(ask([](UserPermissionsQuery& query) { query.tenants = Texts(); }),
                 "get_user_permissions: tenants is empty. Leave it out to get everything");
  expect_refused(ask([](UserPermissionsQuery& query) { query.resources = Texts(); }),
                 "get_user_permissions: resources is empty. Leave it out to get everything");
  expect_refused(ask([](UserPermissionsQuery& query) { query.resource_types = Texts(); }),
                 "get_user_permissions: resource_types is empty. Leave it out to get everything");
  expect_refused(ask([](UserPermissionsQuery& query) { query.tenants = {"acme", " "}; }),
                 "get_user_permissions: tenants is blank");
}

TEST_F(RequestsTest, ATextThatIsNotUtf8IsRefused) {
  User user = "john";
  user.email = invalid;
  expect_refused([&] { static_cast<void>(client.check(invalid, "read", "document")); },
                 "check: user.key is not valid UTF-8");
  expect_refused([&] { static_cast<void>(client.check(user, "read", "document")); },
                 "check: user.email is not valid UTF-8");
  expect_refused(
      [&] { static_cast<void>(client.check("john", "read", "document", {{"a", invalid}})); },
      "check: context.a is not valid UTF-8");
}

// The header for a proxy

TEST_F(RequestsTest, TheHeaderNamesATenantThatItCanHold) {
  const std::vector<std::string> tenants{"acme", "a!~%,b", "a b", "\xC3\xA9t\xC3\xA9", "a\nb"};
  Resource resource = "document";
  std::vector<std::string> headers;
  for (const std::string& tenant : tenants) {
    server.then(200, allowed).then(200, allowed);
    resource.tenant = tenant;
    EXPECT_TRUE(client.check("john", "read", resource));
    EXPECT_TRUE(client.check_url("john", "GET", "/a", tenant));
    const std::vector<Received> sent = server.requests();
    headers.push_back(sent.at(sent.size() - 2).header("X-Tenant-ID"));
    EXPECT_EQ(sent.back().header("X-Tenant-ID"), headers.back());
  }
  EXPECT_THAT(headers, ElementsAre("acme", "a!~%,b", "", "", ""));
}

TEST_F(RequestsTest, OtherCallsHaveNoHeaderForTheTenant) {
  server.then(200, R"({"allow": [{"allow": true}]})").then(200, R"({"allowed_tenants": []})");
  static_cast<void>(client.bulk_check({{"john", "read", "document"}}));
  static_cast<void>(client.check_in_all_tenants("john", "read", "document"));
  for (const Received& each : server.requests()) EXPECT_EQ(each.header("X-Tenant-ID"), "");
}

}  // namespace
}  // namespace permit::test
