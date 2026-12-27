#include <permit/models.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "generated/codecs.h"
#include "json/body.h"

namespace permit::test {
namespace {

using detail::Codec;
using detail::InvalidReply;
using testing::AllOf;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Optional;
using testing::ThrowsMessage;

constexpr const char* first_day = "2026-01-02T03:04:05Z";

template <class T>
std::string written(const T& value) {
  return Codec<T>::write(value).dump();
}

template <class T>
T read(const Json& json) {
  return Codec<T>::read(json, detail::Where{"the reply", ""});
}

template <class T>
std::string printed(const T& value) {
  std::ostringstream out;
  out << value;
  return out.str();
}

/// Returns a user with the fields that every reply has.
JsonObject user_reply() {
  return {{"id", "u1"},
          {"key", "anna"},
          {"organization_id", "o1"},
          {"project_id", "p1"},
          {"environment_id", "e1"},
          {"created_at", first_day},
          {"updated_at", first_day}};
}

// Requests

TEST(RequestModelTest, SendsOnlyWhatIsSet) {
  UserCreate user("anna");
  EXPECT_EQ(written(user), R"({"key":"anna"})");
  user.email = "";
  user.attributes = JsonObject{};
  user.role_assignments = std::vector<UserRoleCreate>{};
  EXPECT_EQ(written(user), R"({"attributes":{},"email":"","key":"anna","role_assignments":[]})");
}

TEST(RequestModelTest, SendsNullOnlyForAClearedField) {
  UserUpdate changes;
  EXPECT_EQ(written(changes), "{}");
  changes.email = nullptr;
  EXPECT_EQ(written(changes), R"({"email":null})");
  static_assert(!std::is_assignable_v<decltype(UserCreate::email)&, std::nullptr_t>);
}

TEST(RequestModelTest, KeepsTheNameThatTheApiHas) {
  ResourceRoleUpdate changes;
  changes.extended_roles = std::vector<std::string>{"viewer"};
  EXPECT_EQ(written(changes), R"({"extends":["viewer"]})");
}

TEST(RequestModelTest, SendsAnEnumAsItsText) {
  EnvironmentCopyTarget target;
  target.existing = "e2";
  EnvironmentCopy copy(target);
  copy.conflict_strategy = EnvironmentCopyConflictStrategy::overwrite;
  EXPECT_EQ(written(copy), R"({"conflict_strategy":"overwrite","target_env":{"existing":"e2"}})");
}

TEST(RequestModelTest, AlwaysSendsARequiredFieldThatCanBeNull) {
  UserInviteCreate invite("anna@example.com", "r1", "t1", UserInviteStatus::pending);
  invite.key = "anna";
  EXPECT_EQ(written(invite),
            R"({"email":"anna@example.com","first_name":null,"key":"anna","last_name":null,)"
            R"("resource_instance_id":null,"role_id":"r1","status":"pending","tenant_id":"t1"})");
}

TEST(RequestModelTest, ARequiredFieldThatClearsHasToBeSet) {
  UserInviteUpdate invite("anna@example.com", "r1", "t1", UserInviteStatus::pending);
  EXPECT_THAT(
      [&] { static_cast<void>(written(invite)); },
      ThrowsMessage<std::invalid_argument>(HasSubstr("UserInviteUpdate.first_name is not")));
  ProxyConfigCreate config("proxy", "Proxy");
  EXPECT_THAT([&] { static_cast<void>(written(config)); },
              ThrowsMessage<std::invalid_argument>(HasSubstr("ProxyConfigCreate.secret is not")));
  config.secret = nullptr;
  EXPECT_EQ(written(config), R"({"key":"proxy","name":"Proxy","secret":null})");
  config.secret = ProxyConfigSecret::headers({{"X-Key", "k3y"}});
  EXPECT_EQ(written(config), R"({"key":"proxy","name":"Proxy","secret":{"X-Key":"k3y"}})");
}

TEST(RequestModelTest, TheFlagOfADerivationIsAlwaysSent) {
  RoleDerivationSettings settings;
  EXPECT_EQ(written(settings), R"({"no_direct_roles_on_object":false})");
  settings.no_direct_roles_on_object = true;
  EXPECT_EQ(written(settings), R"({"no_direct_roles_on_object":true})");
}

TEST(RequestModelTest, AFlagOfAConstructorTakesOnlyABool) {
  static_assert(std::is_constructible_v<PolicyGuardRuleCreate, std::string, const char*, bool>);
  static_assert(!std::is_constructible_v<PolicyGuardRuleCreate, std::string, std::string, int>);
  static_assert(
      !std::is_constructible_v<PolicyGuardRuleCreate, std::string, std::string, const char*>);
  EXPECT_EQ(written(PolicyGuardRuleCreate("document", "read", false)),
            R"({"action_key":"read","is_allowed":false,"resource_key":"document"})");
}

// Replies

TEST(ReplyModelTest, ReadsWhatTheApiSends) {
  JsonObject json = user_reply();
  json["email"] = "anna@example.com";
  json["attributes"] = JsonObject{{"level", 3}};
  json["roles"] = JsonArray{JsonObject{{"role", "admin"}, {"tenant", "acme"}}};
  json["a_later_field"] = true;
  const auto user = read<UserRead>(json);
  EXPECT_EQ(user.key, "anna");
  EXPECT_EQ(user.email, "anna@example.com");
  EXPECT_EQ(user.first_name, std::nullopt);
  EXPECT_EQ(user.attributes.at("level"), Json(3));
  ASSERT_EQ(user.roles.size(), 1U);
  EXPECT_EQ(user.roles[0].tenant, "acme");
  EXPECT_EQ(Codec<Timestamp>::write(user.created_at), Json(first_day));
}

TEST(ReplyModelTest, NeedsItsRequiredFields) {
  for (const auto& [name, value] : user_reply()) {
    JsonObject json = user_reply();
    json.erase(name);
    EXPECT_THAT([&] { static_cast<void>(read<UserRead>(json)); },
                ThrowsMessage<InvalidReply>("UserRead." + name + " is missing"));
  }
}

TEST(ReplyModelTest, AnErrorInAPartNamesThePart) {
  JsonObject json = user_reply();
  json["roles"] = JsonArray{JsonObject{{"role", 1}, {"tenant", "acme"}}};
  EXPECT_THAT([&] { static_cast<void>(read<UserRead>(json)); },
              ThrowsMessage<InvalidReply>("UserRole.role must be a text"));
}

TEST(ReplyModelTest, NullAndAMissingFieldAreTheDefault) {
  JsonObject json = user_reply();
  json["attributes"] = nullptr;
  json["email"] = nullptr;
  const auto user = read<UserRead>(json);
  EXPECT_THAT(user.attributes, IsEmpty());
  EXPECT_THAT(user.roles, IsEmpty());
  EXPECT_EQ(user.email, std::nullopt);
  EXPECT_EQ(user, read<UserRead>(user_reply()));
}

TEST(ReplyModelTest, ReadsACredential) {
  const auto login = read<ElementsLogin>(
      JsonObject{{"redirect_url", "https://example.com/?t=t0ken"}, {"element_bearer_token", "b"}});
  EXPECT_EQ(login.redirect_url, Secret("https://example.com/?t=t0ken"));
  EXPECT_THAT(login.elements_token, Optional(Secret("b")));
}

TEST(ReplyModelTest, AnEmptyOneClaimsNothing) {
  EXPECT_FALSE(AccessRequestListItem().status.is_known());
  EXPECT_FALSE(MappingRule().http_method.is_known());
}

// Both directions

TEST(BothDirectionsTest, AConfigThatWasReadCanBeSent) {
  const auto config = read<JwksConfig>(
      JsonObject{{"audience", "a"}, {"issuer", nullptr}, {"jwks", nullptr}, {"ttl", 600}});
  EXPECT_THAT(config.audience.value(), Optional(ElementsAre("a")));
  EXPECT_EQ(written(config), R"({"audience":["a"],"ttl":600})");
}

TEST(BothDirectionsTest, AModelWithArgumentsCanBeRead) {
  const auto rule = read<MappingRule>(
      JsonObject{{"http_method", "delete"}, {"resource", "document"}, {"url", "u"}});
  EXPECT_EQ(rule, MappingRule(MappingRuleHttpMethod::delete_, "u", "document"));
  EXPECT_EQ(written(rule), R"({"http_method":"delete","resource":"document","url":"u"})");
  EXPECT_THAT([] { static_cast<void>(read<MappingRule>(JsonObject{{"url", "u"}})); },
              ThrowsMessage<InvalidReply>("MappingRule.http_method is missing"));
}

// Compare and print

TEST(ModelTextTest, EqualModelsHaveEqualFields) {
  const UserCreate left("anna");
  UserCreate right("anna");
  EXPECT_TRUE(left == right);
  right.email = "anna@example.com";
  EXPECT_TRUE(left != right);
  EXPECT_FALSE(left == right);
}

TEST(ModelTextTest, HidesPersonalFields) {
  UserCreate user("anna");
  EXPECT_EQ(printed(user), "UserCreate{key=anna}");
  user.email = "anna@example.com";
  user.attributes = JsonObject{{"iban", "NO93"}};
  EXPECT_EQ(printed(user), "UserCreate{key=anna, attributes=[REDACTED], email=[REDACTED]}");
}

TEST(ModelTextTest, HidesCredentialsAlsoInsideOfAnotherModel) {
  ProxyConfigRead config;
  config.key = "proxy";
  config.secret = ProxyConfigSecret::bearer("t0ken");
  MappingRule rule(MappingRuleHttpMethod::get, "u", "document");
  rule.headers = std::map<std::string, std::string>{{"X-Key", "k3y"}};
  config.mapping_rules.push_back(rule);
  EXPECT_THAT(printed(config), AllOf(HasSubstr("key=proxy"), HasSubstr("secret=[REDACTED]"),
                                     HasSubstr("mapping_rules=[MappingRule{http_method=get, url=u, "
                                               "resource=document, headers=[REDACTED]}]"),
                                     Not(HasSubstr("t0ken")), Not(HasSubstr("k3y"))));
}

}  // namespace
}  // namespace permit::test
