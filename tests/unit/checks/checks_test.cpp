#include <permit/checks.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <permit/auth_zen.h>

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Optional;

TEST(UserTest, ATextIsTheKey) {
  const std::string text = "john:doe";
  EXPECT_EQ(User(text).key, "john:doe");
  EXPECT_EQ(User(std::string_view(text)).key, "john:doe");
  EXPECT_EQ(User("john:doe").key, "john:doe");
  const char* const nothing = nullptr;
  EXPECT_THROW(static_cast<void>(User(nothing)), std::invalid_argument);
}

TEST(ResourceTest, ATextWithoutAColonIsAType) {
  const Resource document = "document";
  EXPECT_EQ(document.type, "document");
  EXPECT_EQ(document.key, std::nullopt);
}

TEST(ResourceTest, TheFirstColonSplitsATypeFromAKey) {
  const Resource readme = std::string("document:readme");
  EXPECT_EQ(readme.type, "document");
  EXPECT_THAT(readme.key, Optional(std::string("readme")));
  EXPECT_THAT(Resource(std::string_view("document:a:b")).key, Optional(std::string("a:b")));
}

TEST(ResourceTest, AColonAtAnEndLeavesAnEmptyText) {
  EXPECT_THAT(Resource("document:").key, Optional(std::string()));
  EXPECT_EQ(Resource(":readme").type, "");
  EXPECT_THAT(Resource(":readme").key, Optional(std::string("readme")));
}

TEST(ResourceTest, TwoTextsAreTakenAsTheyAre) {
  const std::string type = "document";
  const std::string key = "a:b";
  for (const Resource& readme :
       {Resource("document", "a:b"), Resource("document", key),
        Resource("document", std::string_view(key)), Resource(type, key), Resource(type, "a:b")}) {
    EXPECT_EQ(readme.type, "document");
    EXPECT_THAT(readme.key, Optional(key));
  }
}

TEST(ResourceTest, ANullPointerThrows) {
  const char* const nothing = nullptr;
  const std::string type = "document";
  EXPECT_THROW(static_cast<void>(Resource(nothing)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(Resource("document", nothing)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(Resource(type, nothing)), std::invalid_argument);
}

TEST(UserPermissionsQueryTest, TakesAFilterInBraces) {
  UserPermissionsQuery query("john");
  query.tenants = {"acme"};
  query.resource_types = {"document", "__tenant"};
  EXPECT_THAT(query.tenants, Optional(ElementsAre("acme")));
  EXPECT_THAT(query.resource_types, Optional(ElementsAre("document", "__tenant")));
  EXPECT_EQ(query.resources, std::nullopt);
}

/// Fails unless a value equals itself, and none of the others.
template <class T>
void expect_only_equal_to_itself(const T& value, const std::vector<T>& others) {
  // The copy is what this test is about.
  const T copy = value;  // NOLINT(performance-unnecessary-copy-initialization)
  EXPECT_TRUE(value == copy);
  EXPECT_FALSE(value != copy);
  for (const T& other : others) {
    EXPECT_FALSE(value == other);
    EXPECT_TRUE(value != other);
  }
}

TEST(LocalRoleAssignmentTest, ComparesEveryField) {
  expect_only_equal_to_itself<LocalRoleAssignment>({"john", "editor", "acme", {}},
                                                   {{"jane", "editor", "acme", {}},
                                                    {"john", "viewer", "acme", {}},
                                                    {"john", "editor", "globex", {}},
                                                    {"john", "editor", "acme", "document:a"}});
}

TEST(AuthZenSubjectTest, ComparesEveryField) {
  AuthZenSubject with_properties("user", "john");
  with_properties.properties = {{"level", 3}};
  expect_only_equal_to_itself<AuthZenSubject>(
      {"user", "john"}, {{"robot", "john"}, {"user", "jane"}, with_properties});
}

TEST(AuthZenSubjectTest, TakesAnyKindOfText) {
  const std::string id = "john";
  EXPECT_EQ(AuthZenSubject("user", id), AuthZenSubject("user", "john"));
  EXPECT_EQ(AuthZenSubject("user", id).id, "john");
}

TEST(AuthZenSubjectTest, ANullPointerAsTheIdThrows) {
  const char* const nothing = nullptr;
  EXPECT_THROW(static_cast<void>(AuthZenSubject("user", nothing)), std::invalid_argument);
}

TEST(AuthZenResourceTest, TakesAnyKindOfText) {
  const std::string id = "budget";
  EXPECT_EQ(AuthZenResource("document", id), AuthZenResource("document", "budget"));
  EXPECT_THAT(AuthZenResource("document", id).id, Optional(id));
}

TEST(AuthZenResourceTest, ANullPointerAsTheIdThrows) {
  const char* const nothing = nullptr;
  EXPECT_THROW(static_cast<void>(AuthZenResource("document", nothing)), std::invalid_argument);
}

TEST(AuthZenResourceTest, ComparesEveryField) {
  AuthZenResource in_tenant("document", "budget");
  in_tenant.tenant = "acme";
  AuthZenResource with_properties("document", "budget");
  with_properties.properties = {{"size", 1}};
  expect_only_equal_to_itself<AuthZenResource>({"document", "budget"}, {{"folder", "budget"},
                                                                        {"document", "other"},
                                                                        AuthZenResource("document"),
                                                                        in_tenant,
                                                                        with_properties});
}

}  // namespace
}  // namespace permit::test
