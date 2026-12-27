#include "core/call.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::Call;
using detail::Query;
using detail::Resend;
using detail::Route;
using testing::AllOf;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Pair;
using testing::ThrowsMessage;

constexpr Route route{
    "get_user", "GET", "/v2/facts/{proj_id}/{env_id}/users/{user_id}", "/x", Resend::if_failed,
    false,      false};

TEST(QueryTest, KeepsTheOrderAndLeavesOutWhatIsNotSet) {
  Query query("list_users");
  query.add("search", "a b")
      .add("unset", std::nullopt)
      .add("empty", "")
      .add_key("role", "editor")
      .add_key("no_role", std::nullopt)
      .add_keys("user", {{"x", "y"}})
      .add_keys("no_users", std::nullopt)
      .add_number("page", 2)
      .add_number("no_page", std::nullopt)
      .add_flag("detailed", true)
      .add_flag("other", false);
  EXPECT_THAT(query.items(),
              ElementsAre(Pair("search", "a b"), Pair("empty", ""), Pair("role", "editor"),
                          Pair("user", "x"), Pair("user", "y"), Pair("page", "2"),
                          Pair("detailed", "true")));
}

TEST(QueryTest, RefusesWhatTheApiWouldReadAsNothing) {
  Query query("list_users");
  const std::string hint = " is blank. Give it a value, or leave it out";
  EXPECT_THAT([&] { query.add_key("role", " "); },
              ThrowsMessage<std::invalid_argument>("list_users: role" + hint));
  EXPECT_THAT([&] { query.add_keys("user", {{"a", ""}}); },
              ThrowsMessage<std::invalid_argument>("list_users: user" + hint));
  EXPECT_THAT([&] { query.add_keys("user", std::vector<std::string>{}); },
              ThrowsMessage<std::invalid_argument>(
                  "list_users: user is empty. Leave it out to get everything"));
}

TEST(QueryTest, RefusesTextThatIsNotUtf8WithoutShowingIt) {
  Query query("list_users");
  for (const auto& add : {&Query::add, &Query::add_key}) {
    EXPECT_THAT([&] { (query.*add)("search", "private\xFF"); },
                ThrowsMessage<std::invalid_argument>("list_users: search is not valid UTF-8"));
  }
  EXPECT_THAT(query.items(), IsEmpty());
}

TEST(QueryTest, AddsAttributesAsTheApiStoresThem) {
  Query query("list_users");
  query.add_attributes({{"level", 3}, {"active", true}, {"name", ""}, {"rate", 1e7}});
  EXPECT_THAT(query.items(), ElementsAre(Pair("attr_active", "true"), Pair("attr_level", "3"),
                                         Pair("attr_name", ""), Pair("attr_rate", "10000000.0")));
}

TEST(QueryTest, RefusesAnAttributeThatCannotBeAFilter) {
  Query query("list_users");
  for (const Json& value : {Json(), Json(JsonArray{1}), Json(JsonObject{{"secret", 1}})}) {
    EXPECT_THAT([&] { query.add_attributes({{"tags", value}}); },
                ThrowsMessage<std::invalid_argument>(
                    AllOf(HasSubstr("list_users: attributes.tags is a list, an object or null"),
                          Not(HasSubstr("secret")))));
  }
  EXPECT_THAT([&] { query.add_attributes({{" ", 1}}); },
              ThrowsMessage<std::invalid_argument>("list_users: a name in attributes is blank"));
  EXPECT_THAT(
      [&] { query.add_attributes({{"\xFF", 1}}); },
      ThrowsMessage<std::invalid_argument>("list_users: a name in attributes is not valid UTF-8"));
  EXPECT_THAT([&] { query.add_attributes({{"a", "private\xFF"}}); },
              ThrowsMessage<std::invalid_argument>("list_users: attr_a is not valid UTF-8"));
}

TEST(SecondsTextTest, IsAPlainDecimalWithoutZerosAtTheEnd) {
  using std::chrono::milliseconds;
  EXPECT_EQ(detail::seconds_text(milliseconds(0)), "0");
  EXPECT_EQ(detail::seconds_text(milliseconds(1)), "0.001");
  EXPECT_EQ(detail::seconds_text(milliseconds(1050)), "1.05");
  EXPECT_EQ(detail::seconds_text(milliseconds(1500)), "1.5");
  EXPECT_EQ(detail::seconds_text(milliseconds(60000)), "60");
  EXPECT_EQ(detail::seconds_text(std::chrono::hours(24 * 365)), "31536000");
}

TEST(CallTest, HasItsTargetAndItsKeys) {
  EXPECT_EQ(Call::to_api(route, {"p", "e", "ann"}).target, Call::Target::api);
  EXPECT_EQ(Call::in_scope(route, {"ann"}).target, Call::Target::api_in_scope);
  EXPECT_EQ(Call::fact(route, {"ann"}).target, Call::Target::fact);
  EXPECT_EQ(Call::to_pdp(route).target, Call::Target::pdp);
  const Call call = Call::to_api(route, {"p", "e", "ann"});
  EXPECT_THAT(call.keys, ElementsAre("p", "e", "ann"));
  EXPECT_EQ(call.route.operation, "get_user");
  EXPECT_FALSE(call.body);
}

TEST(CallTest, TheQueryOfACallNamesItsOperation) {
  Call call = Call::in_scope(route, {"ann"});
  EXPECT_THAT([&] { call.query.add_key("role", ""); },
              ThrowsMessage<std::invalid_argument>(HasSubstr("get_user: role is blank")));
}

}  // namespace
}  // namespace permit::test
