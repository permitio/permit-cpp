#include "conformance/calls.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <permit/client_options.h>
#include <permit/json.h>
#include <permit/page.h>

#include "generated/arguments.h"

namespace permit::test {
namespace {

using nlohmann::json;
using std::chrono::milliseconds;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::Pair;
using testing::ThrowsMessage;

/// The names that nobody read, or an empty text.
std::string unread(const Arguments& args) {
  try {
    args.require_all_read();
    return "";
  } catch (const UsageError& error) {
    return error.what();
  }
}

TEST(ArgumentsTest, ReadsAKeyOfThePath) {
  Arguments args(json{{"path", {{"user_id", "ann"}}}});
  EXPECT_EQ(args.path("user_id"), "ann");
  EXPECT_EQ(unread(args), "");
}

TEST(ArgumentsTest, CannotGiveNullOrANumberAsAKey) {
  Arguments args(json{{"path", {{"user_id", nullptr}, {"tenant_id", 1}}}});
  EXPECT_THAT([&] { static_cast<void>(args.path("user_id")); },
              ThrowsMessage<Unsupported>("typed"));
  EXPECT_THAT([&] { static_cast<void>(args.path("tenant_id")); },
              ThrowsMessage<Unsupported>("typed"));
}

TEST(ArgumentsTest, NamesAKeyThatIsMissing) {
  Arguments args(json::object());
  EXPECT_THAT([&] { static_cast<void>(args.path("user_id")); },
              ThrowsMessage<UsageError>(HasSubstr("user_id")));
  EXPECT_THAT([&] { static_cast<void>(args.body<Json>()); },
              ThrowsMessage<UsageError>(HasSubstr("body")));
  EXPECT_THAT([&] { static_cast<void>(args.token()); },
              ThrowsMessage<UsageError>(HasSubstr("token")));
}

TEST(ArgumentsTest, RefusesArgumentsThatAreNoObject) {
  EXPECT_THROW(static_cast<void>(Arguments(json::array())), UsageError);
}

TEST(ArgumentsTest, KeepsTheDefaultOfAFilterThatIsNotThere) {
  Arguments args(json{{"query", {{"search", "an"}, {"include_total", true}}}});
  std::optional<std::string> search;
  std::optional<std::string> role = "editor";
  bool include_total = false;
  bool is_detailed = true;
  args.query("search", search);
  args.query("role", role);
  args.query("include_total", include_total);
  args.query("detailed", is_detailed);
  EXPECT_EQ(search, "an");
  EXPECT_EQ(role, "editor");
  EXPECT_TRUE(include_total);
  EXPECT_TRUE(is_detailed);
  EXPECT_EQ(unread(args), "");
}

TEST(ArgumentsTest, CannotGiveNullAsAFilter) {
  Arguments args(json{{"query", {{"search", nullptr}}}});
  std::optional<std::string> search;
  EXPECT_THROW(args.query("search", search), Unsupported);
}

TEST(ArgumentsTest, ReadsAWaitInSeconds) {
  const auto wait_of = [](const json& seconds) {
    return Arguments(json{{"query", {{"wait", seconds}}}}).wait();
  };
  EXPECT_EQ(wait_of(2.5), milliseconds(2500));
  EXPECT_EQ(wait_of(0), milliseconds(0));
  EXPECT_EQ(wait_of(-1), milliseconds(-1000));
  EXPECT_THROW(wait_of(nullptr), Unsupported);
  EXPECT_THROW(wait_of("2"), Unsupported);
  EXPECT_THROW(wait_of(1e300), Unsupported);
  EXPECT_EQ(Arguments(json::object()).wait(), std::nullopt);
}

TEST(ArgumentsTest, ReadsThePaging) {
  Arguments args(json{{"query", {{"page", 0}, {"per_page", 500}}}});
  ListOptions options;
  args.paging(options);
  EXPECT_EQ(options.page, 0);
  EXPECT_EQ(options.per_page, 500);
  EXPECT_EQ(unread(args), "");
}

TEST(ArgumentsTest, CannotGiveAPageOutsideOfInt) {
  Arguments args(json{{"query", {{"page", std::int64_t{4'294'967'296}}}}});
  ListOptions options;
  EXPECT_THROW(args.paging(options), Unsupported);
}

TEST(ArgumentsTest, ReadsEveryFilterForAnAttribute) {
  Arguments args(json{{"query", {{"attr_tier", 1}, {"attr_a/b", nullptr}}}});
  JsonObject attributes;
  args.attributes(attributes);
  EXPECT_THAT(attributes, ElementsAre(Pair("a/b", Json(nullptr)), Pair("tier", Json(1))));
  EXPECT_EQ(unread(args), "");
}

TEST(ArgumentsTest, ReadsPartsOfTheBody) {
  Arguments args(json{{"body", {{"action", {{"name", "read"}}}, {"tenant", "acme"}}}});
  std::optional<std::string> tenant;
  std::optional<std::string> user;
  std::string method = "GET";
  args.body("tenant", tenant);
  args.body("user", user);
  args.body("http_method", method);
  EXPECT_EQ(args.body<std::string>("action.name"), "read");
  EXPECT_EQ(tenant, "acme");
  EXPECT_EQ(user, std::nullopt);
  EXPECT_EQ(method, "GET");
  EXPECT_EQ(unread(args), "");
}

TEST(ArgumentsTest, KeepsWhatTheModelsPrint) {
  Arguments args(json{{"body", {{"key", "ann"}}}});
  const auto user = args.body<UserCreate>();
  EXPECT_THAT(args.shown(), ElementsAre(printed(user)));
  EXPECT_THAT(printed(user), HasSubstr("ann"));
}

TEST(ArgumentsTest, FindsWhatNobodyRead) {
  const auto unread_of = [](const json& args) { return unread(Arguments(args)); };
  EXPECT_THAT(unread_of({{"query", {{"search", "an"}}}}), HasSubstr("/query/search"));
  EXPECT_THAT(unread_of({{"path", {{"user_id", nullptr}}}}), HasSubstr("/path/user_id"));
  EXPECT_THAT(unread_of({{"body", json::object()}}), HasSubstr("/body"));
  EXPECT_THAT(unread_of({{"body", json::array()}}), HasSubstr("/body"));
  EXPECT_THAT(unread_of({{"token", "a token"}}), HasSubstr("/token"));
  EXPECT_THAT(unread_of({{"header", {{"name", "value"}}}}), HasSubstr("/header"));
  EXPECT_THAT(unread_of({{"header", json::object()}}), HasSubstr("/header"));
  EXPECT_EQ(unread_of({{"path", json::object()}, {"query", json::object()}}), "");
}

TEST(ArgumentsTest, FindsAPartOfTheBodyThatNobodyRead) {
  Arguments args(json{{"body", {{"action", {{"name", "read"}, {"properties", {{"a", 1}}}}}}}});
  static_cast<void>(args.body<std::string>("action.name"));
  EXPECT_THAT(unread(args), HasSubstr("/body/action/properties"));
}

TEST(ArgumentsTest, DoesNotHideAnArgumentThatCannotBeRead) {
  Arguments args(json{{"path", {{"user_id", nullptr}}}, {"query", {{"search", "an"}}}});
  EXPECT_THROW(static_cast<void>(args.path("user_id")), Unsupported);
  EXPECT_EQ(unread(args), "");
}

/// A client that these calls do not use.
Handle any_handle() {
  ClientOptions options;
  options.api_key = "permit_key_of_a_test";
  return Handle(Client(options));
}

/// Three numbers on pages of two. `reads` counts the pages.
Paged<std::int64_t> three_numbers(const std::shared_ptr<int>& reads) {
  return {[reads](int page) {
            ++*reads;
            if (page == 1) return Page<std::int64_t>{{1, 2}};
            if (page == 2) return Page<std::int64_t>{{3}};
            return Page<std::int64_t>{{}};
          },
          1};
}

TEST(CallsTest, ReturnsNullForACallWithoutAResult) {
  Calls calls;
  calls.add("users.delete", [](const Handle&, Arguments&) {});
  Arguments args(json::object());
  const Result result = calls.all().at("users.delete").once(any_handle(), args);
  EXPECT_EQ(result.json, nullptr);
  EXPECT_EQ(result.printed, "");
}

TEST(CallsTest, StopsAtTheLastItemThatItWasAskedFor) {
  const auto reads = std::make_shared<int>(0);
  Calls calls;
  calls.add_list(
      "numbers.list", [](const Handle&, Arguments&) { return Page<std::int64_t>{{1, 2}, 3}; },
      [&](const Handle&, Arguments&) { return three_numbers(reads); });
  const auto take = [&](std::optional<std::size_t> most) {
    Arguments args(json::object());
    *reads = 0;
    return calls.all().at("numbers.list").take(any_handle(), args, most);
  };
  EXPECT_EQ(take(0), std::pair(json::array(), false));
  EXPECT_EQ(*reads, 0);
  EXPECT_EQ(take(2), std::pair(json({1, 2}), false));
  EXPECT_EQ(*reads, 1);
  EXPECT_EQ(take(3), std::pair(json({1, 2, 3}), false));
  EXPECT_EQ(*reads, 2);
  EXPECT_EQ(take(std::nullopt), std::pair(json({1, 2, 3}), true));
  EXPECT_EQ(*reads, 3);
}

}  // namespace
}  // namespace permit::test
