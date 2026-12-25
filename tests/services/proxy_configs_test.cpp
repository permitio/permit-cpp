#include <permit/services/proxy_configs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::ThrowsMessage;

using ProxyConfigsServiceTest = ServiceTest;

constexpr const char* proxy_config_json = R"({
  "key": "stripe", "name": "Stripe", "secret": "********", "id": "1", "organization_id": "o",
  "project_id": "p", "environment_id": "e", "created_at": "2026-01-01T00:00:00Z",
  "updated_at": "2026-01-01T00:00:00Z"
})";

ProxyConfigCreate stripe(ProxyConfigSecret secret) {
  ProxyConfigCreate config("stripe", "Stripe");
  config.secret = std::move(secret);
  return config;
}

ProxyConfigUpdate change_to(ProxyConfigSecret secret) {
  ProxyConfigUpdate changes;
  changes.secret = std::move(secret);
  return changes;
}

TEST_F(ProxyConfigsServiceTest, SendsTheMechanismOfTheSecret) {
  struct Each {
    ProxyConfigSecret secret;
    std::string mechanism;
    std::string json;
  };
  const std::vector<Each> secrets{
      {ProxyConfigSecret::bearer("a:b"), "Bearer", R"("a:b")"},
      {ProxyConfigSecret::basic("user", "a:b"), "Basic", R"("user:a:b")"},
      {ProxyConfigSecret::headers({{"X-Key", "a"}}), "Headers", R"({"X-Key":"a"})"}};
  for (const Each& each : secrets) {
    const std::string start = R"({"auth_mechanism":")" + each.mechanism + "\",";
    server.then(200, proxy_config_json).then(200, proxy_config_json);
    client.proxy_configs().create(stripe(each.secret));
    EXPECT_EQ(server.requests().back().body,
              start + R"("key":"stripe","name":"Stripe","secret":)" + each.json + "}");
    client.proxy_configs().update("stripe", change_to(each.secret));
    EXPECT_EQ(server.requests().back().body, start + "\"secret\":" + each.json + "}");
  }
}

TEST_F(ProxyConfigsServiceTest, RefusesAMechanismThatDoesNotFitTheSecret) {
  const ProxyConfigsService configs = client.proxy_configs();
  ProxyConfigCreate config = stripe(ProxyConfigSecret::basic("user", "pw7"));
  ProxyConfigUpdate changes = change_to(ProxyConfigSecret::basic("user", "pw7"));
  const std::string message =
      ": the secret needs the auth_mechanism Basic. Leave auth_mechanism out";
  const auto refuses_both = [&] {
    EXPECT_THAT([&] { configs.create(config); },
                ThrowsMessage<std::invalid_argument>("create_proxy_config" + message));
    EXPECT_THAT([&] { configs.update("stripe", changes); },
                ThrowsMessage<std::invalid_argument>("update_proxy_config" + message));
  };
  config.auth_mechanism = AuthMechanism::bearer;
  changes.auth_mechanism = AuthMechanism::bearer;
  refuses_both();
  config.auth_mechanism = nullptr;
  changes.auth_mechanism = nullptr;
  refuses_both();
  EXPECT_THAT(server.requests(), IsEmpty());
}

// The API can know more mechanisms than this version of the SDK.
TEST_F(ProxyConfigsServiceTest, SendsAMechanismThatItDoesNotKnow) {
  server.then(200, proxy_config_json);
  ProxyConfigUpdate changes = change_to(ProxyConfigSecret::basic("user", "a"));
  changes.auth_mechanism = AuthMechanism("Digest");
  client.proxy_configs().update("stripe", changes);
  EXPECT_EQ(server.only_request().body, R"({"auth_mechanism":"Digest","secret":"user:a"})");
}

// Without a mechanism, the API takes any text for a bearer token.
TEST_F(ProxyConfigsServiceTest, CreateNeedsTheMechanismOfATextThatCanBeAPassword) {
  const ProxyConfigsService configs = client.proxy_configs();
  ProxyConfigCreate copy = stripe(ProxyConfigSecret::stored("user:pw7"));
  EXPECT_THAT(
      [&] { configs.create(copy); },
      ThrowsMessage<std::invalid_argument>(
          "create_proxy_config: the secret was read from a proxy config, and can be a "
          "bearer token, or a user name and a password. Also set the auth_mechanism of that "
          "proxy config"));
  EXPECT_THAT(server.requests(), IsEmpty());

  server.then(200, proxy_config_json).then(200, proxy_config_json);
  copy.auth_mechanism = AuthMechanism::basic;
  configs.create(copy);
  EXPECT_THAT(server.requests().back().body, HasSubstr(R"({"auth_mechanism":"Basic",)"));
  configs.create(stripe(ProxyConfigSecret::stored("token")));
  EXPECT_THAT(server.requests().back().body, Not(HasSubstr("auth_mechanism")));
}

TEST_F(ProxyConfigsServiceTest, UpdateWithAStoredSecretKeepsTheMechanism) {
  server.then(200, proxy_config_json).then(200, proxy_config_json);
  client.proxy_configs().update("stripe", change_to(ProxyConfigSecret::bearer("********")));
  EXPECT_EQ(server.requests().back().body, R"({"secret":"********"})");
  client.proxy_configs().update("stripe", change_to(ProxyConfigSecret::stored("user:pw7")));
  EXPECT_EQ(server.requests().back().body, R"({"secret":"user:pw7"})");
}

// With such a secret, the proxy would call the service without a credential.
TEST_F(ProxyConfigsServiceTest, RefusesABlankCredential) {
  struct Each {
    ProxyConfigSecret secret;
    std::string problem;
  };
  const std::vector<Each> secrets{{ProxyConfigSecret::bearer(""), "is blank"},
                                  {ProxyConfigSecret::bearer(" \n"), "is blank"},
                                  {ProxyConfigSecret::basic("", ""), "is blank"},
                                  {ProxyConfigSecret::basic(" ", " "), "is blank"},
                                  {ProxyConfigSecret::stored(""), "is blank"},
                                  {ProxyConfigSecret::headers({}), "has no headers"},
                                  {ProxyConfigSecret::headers({{"X-Key", " "}, {"X-Region", "eu"}}),
                                   "has a header with a blank value"}};
  const ProxyConfigsService configs = client.proxy_configs();
  for (const Each& each : secrets) {
    const std::string message = ": the secret " + each.problem +
                                ". For a proxy config without a credential, assign nullptr to "
                                "secret and auth_mechanism";
    EXPECT_THAT([&] { configs.create(stripe(each.secret)); },
                ThrowsMessage<std::invalid_argument>("create_proxy_config" + message));
    EXPECT_THAT([&] { configs.update("stripe", change_to(each.secret)); },
                ThrowsMessage<std::invalid_argument>("update_proxy_config" + message));
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

// Some services take a key as the user name, and others take it as the password.
TEST_F(ProxyConfigsServiceTest, SendsAUserNameOrAPasswordAlone) {
  server.then(200, proxy_config_json).then(200, proxy_config_json);
  client.proxy_configs().update("stripe", change_to(ProxyConfigSecret::basic("k7", "")));
  EXPECT_EQ(server.requests().back().body, R"({"auth_mechanism":"Basic","secret":"k7:"})");
  client.proxy_configs().update("stripe", change_to(ProxyConfigSecret::basic("", "k7")));
  EXPECT_EQ(server.requests().back().body, R"({"auth_mechanism":"Basic","secret":":k7"})");
}

TEST_F(ProxyConfigsServiceTest, HidesAUserNameWithoutAPasswordInAnError) {
  const ProxyConfigsService configs = client.proxy_configs();
  server.then(400, R"({"detail": "cannot use k7"})");
  EXPECT_THAT([&] { configs.update("stripe", change_to(ProxyConfigSecret::basic("k7", ""))); },
              ThrowsMessage<ApiError>(HasSubstr("cannot use [REDACTED]")));
  // Next to a password, the user name is no secret, and it helps to find the mistake.
  server.then(400, R"({"detail": "cannot use anna"})");
  EXPECT_THAT([&] { configs.update("stripe", change_to(ProxyConfigSecret::basic("anna", "p7"))); },
              ThrowsMessage<ApiError>(HasSubstr("cannot use anna")));
}

TEST_F(ProxyConfigsServiceTest, HidesEachFormOfTheSecretInAnError) {
  const ProxyConfigsService configs = client.proxy_configs();
  // Each reply also repeats the password alone, and the Base64 text of the header of Basic.
  const std::vector<std::pair<std::string, std::string>> passwords{
      {"p7", "dXNlcjpwNw=="}, {"pw7", "dXNlcjpwdzc="}, {"pw78", "dXNlcjpwdzc4"}};
  const auto is_hidden =
      ThrowsMessage<ApiError>(HasSubstr("cannot use [REDACTED], [REDACTED] or [REDACTED]"));
  for (const auto& [password, base64] : passwords) {
    std::string reply = R"({"detail": "cannot use user:)";
    reply.append(password).append(", ").append(password).append(" or ").append(base64).append(
        "\"}");
    server.then(400, reply).then(400, reply);
    const ProxyConfigCreate config = stripe(ProxyConfigSecret::basic("user", password));
    EXPECT_THAT([&] { configs.create(config); }, is_hidden) << password;
    const ProxyConfigUpdate changes = change_to(ProxyConfigSecret::stored("user:" + password));
    EXPECT_THAT([&] { configs.update("stripe", changes); }, is_hidden) << password;
  }
}

TEST_F(ProxyConfigsServiceTest, HidesTheHeadersInAnError) {
  ProxyConfigUpdate changes = change_to(ProxyConfigSecret::headers({{"X-A", "a7"}, {"X-B", "b7"}}));
  MappingRuleUpdate rule(MappingRuleHttpMethod::get, "https://api.example.com/", "document");
  rule.headers = std::map<std::string, std::string>{{"X-Partner", "partner-7"}, {"X-Region", "eu"}};
  changes.mapping_rules = std::vector<MappingRuleUpdate>{rule};
  server.then(400, R"({"detail": "cannot use a7, b7, partner-7 or eu"})");
  // A header of a rule is often no secret, so a short one stays readable.
  EXPECT_THAT(
      [&] { client.proxy_configs().update("stripe", changes); },
      ThrowsMessage<ApiError>(HasSubstr("cannot use [REDACTED], [REDACTED], [REDACTED] or eu")));
}

TEST_F(ProxyConfigsServiceTest, AClosedClientDoesNotLookAtTheSecret) {
  const ProxyConfigsService configs = client.proxy_configs();
  client.close();
  ProxyConfigUpdate changes = change_to(ProxyConfigSecret::bearer("token"));
  changes.auth_mechanism = AuthMechanism::basic;
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { configs.create(ProxyConfigCreate("stripe", "Stripe")); }, is_closed);
  EXPECT_THAT([&] { configs.create(stripe(ProxyConfigSecret::stored("user:pw7"))); }, is_closed);
  EXPECT_THAT([&] { configs.update("stripe", changes); }, is_closed);
}

}  // namespace
}  // namespace permit::test
