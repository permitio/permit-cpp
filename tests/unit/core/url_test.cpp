#include "core/url.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <optional>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::expand;
using detail::KeyRule;
using detail::percent_encode;
using detail::placeholders;
using detail::Query;
using detail::query_text;
using detail::require_key;
using detail::Resend;
using detail::Route;
using testing::AllOf;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::StartsWith;
using testing::ThrowsMessage;

constexpr Route route{"list_roles",
                      "GET",
                      "/v2/users/{user_id}/roles",
                      "/facts/users/{user_id}/roles",
                      Resend::if_failed,
                      false,
                      false};

/// Returns the path with this key, or nothing if the SDK refuses it.
std::optional<std::string> path_with(const std::string& key, bool through_pdp) {
  try {
    return expand(route, route.path, {key}, through_pdp);
  } catch (const std::invalid_argument& error) {
    EXPECT_THAT(error.what(), StartsWith("list_roles: user_id "));
    if (key.size() > 3) {
      EXPECT_THAT(error.what(), Not(HasSubstr(key)));
    }
    return std::nullopt;
  }
}

struct Key {
  std::string name;
  std::string key;
  std::string segment;
};
std::ostream& operator<<(std::ostream& out, const Key& key) { return out << key.name; }

class KeyTest : public testing::TestWithParam<Key> {};
class ApiKeyTest : public testing::TestWithParam<Key> {};
class RefusedKeyTest : public testing::TestWithParam<Key> {};

TEST_P(KeyTest, IsOneSegmentOfThePath) {
  const std::string expected = "/v2/users/" + GetParam().segment + "/roles";
  EXPECT_EQ(path_with(GetParam().key, false), expected);
  EXPECT_EQ(path_with(GetParam().key, true), expected);
}

INSTANTIATE_TEST_SUITE_P(
    Url, KeyTest,
    testing::Values(
        Key{"Email", "ann@example.com", "ann%40example.com"}, Key{"Space", "a b", "a%20b"},
        Key{"SpacesAtTheEnds", " a ", "%20a%20"}, Key{"Plus", "a+b", "a%2Bb"},
        Key{"Percent", "100%", "100%25"}, Key{"PercentAndOneDigit", "%2", "%252"},
        Key{"PercentAndALetter", "%zz", "%25zz"}, Key{"Accent", "\xC3\xA9t", "%C3%A9t"},
        Key{"Emoji", "\xF0\x9F\x98\x80", "%F0%9F%98%80"},
        Key{"Marks", "a:b|c&d=e", "a%3Ab%7Cc%26d%3De"}, Key{"SemicolonInside", "a;b", "a%3Bb"},
        Key{"Placeholder", "{user_id}", "%7Buser_id%7D"}, Key{"ThreeDots", "...", "..."},
        Key{"DotAtTheStart", ".a", ".a"}, Key{"DotsInside", "a..b", "a..b"},
        Key{"Unreserved", "a-b_c.d~e9Z", "a-b_c.d~e9Z"}, Key{"Quotes", "a'b\"c", "a%27b%22c"},
        Key{"Brackets", "a[b]<c>", "a%5Bb%5D%3Cc%3E"},
        Key{"NoBreakSpaceInside", "a\xC2\xA0z", "a%C2%A0z"},
        Key{"Long", std::string(8'000, 'k'), std::string(8'000, 'k')}),
    [](const auto& test) { return test.param.name; });

TEST_P(ApiKeyTest, IsEncodedForTheApiAndRefusedForThePdp) {
  EXPECT_EQ(path_with(GetParam().key, false), "/v2/users/" + GetParam().segment + "/roles");
  EXPECT_EQ(path_with(GetParam().key, true), std::nullopt);
}

INSTANTIATE_TEST_SUITE_P(Url, ApiKeyTest,
                         testing::Values(Key{"QuestionMark", "a?b", "a%3Fb"},
                                         Key{"NumberSign", "a#b", "a%23b"},
                                         Key{"Backslash", "a\\b", "a%5Cb"},
                                         Key{"OnlyABackslash", "\\", "%5C"},
                                         Key{"BackslashAndDotsBeforeALetter", "a\\..b", "a%5C..b"},
                                         Key{"BackslashAndThreeDots", "a\\...", "a%5C..."},
                                         Key{"EscapedSlash", "a%2Fb", "a%252Fb"},
                                         Key{"EscapedDots", "%2e%2e", "%252e%252e"},
                                         Key{"SemicolonAtTheEnd", "a;", "a%3B"}),
                         [](const auto& test) { return test.param.name; });

TEST_P(RefusedKeyTest, IsRefusedForBothServers) {
  EXPECT_EQ(path_with(GetParam().key, false), std::nullopt);
  EXPECT_EQ(path_with(GetParam().key, true), std::nullopt);
}

INSTANTIATE_TEST_SUITE_P(
    Url, RefusedKeyTest,
    testing::Values(Key{"Empty", "", {}}, Key{"Space", " ", {}}, Key{"Tab", "\t", {}},
                    Key{"UnicodeSpace", "\xE2\x80\x83", {}}, Key{"Dot", ".", {}},
                    Key{"Dots", "..", {}}, Key{"DotsAndBackslash", "..\\a", {}},
                    Key{"DotAndBackslash", ".\\a", {}}, Key{"BackslashAndDots", "a\\..", {}},
                    Key{"BackslashAndDot", "a\\.", {}},
                    Key{"DotsBetweenBackslashes", "a\\..\\b", {}}, Key{"Slash", "a/b", {}},
                    Key{"OnlyASlash", "/", {}}, Key{"OtherPath", "../tenants/t", {}},
                    Key{"LongerPath", "bob/roles", {}}, Key{"LineBreak", "a\nb", {}},
                    Key{"NulByte", std::string("a\0b", 3), {}},
                    Key{"Delete",
                        "a\x7F"
                        "b",
                        {}},
                    Key{"FirstOfTheHighControls", "a\xC2\x80z", {}},
                    Key{"LastOfTheHighControls", "a\xC2\x9Fz", {}},
                    Key{"NotUtf8", "fie\xEE\xA0", {}}),
    [](const auto& test) { return test.param.name; });

TEST(UrlTest, SaysWhatIsWrongWithAKey) {
  const auto text = [](const std::string& key, KeyRule rule) -> std::string {
    try {
      require_key("the project in ClientOptions::scope", key, rule);
    } catch (const std::invalid_argument& error) {
      return error.what();
    }
    return "";
  };
  EXPECT_EQ(text("", KeyRule::api), "the project in ClientOptions::scope is blank");
  EXPECT_THAT(text("a/b", KeyRule::api), HasSubstr("has a slash"));
  EXPECT_THAT(text("..", KeyRule::api), HasSubstr("has a segment . or .."));
  EXPECT_THAT(text("a\nb", KeyRule::api), HasSubstr("has a control character"));
  EXPECT_THAT(text("a\xFF", KeyRule::api), HasSubstr("is not valid UTF-8"));
  EXPECT_THAT(text("a?", KeyRule::strict), HasSubstr("has one of \\ ? #"));
  EXPECT_THAT(text("a%2f", KeyRule::strict), HasSubstr("has a percent escape"));
  EXPECT_THAT(text("a;", KeyRule::strict), HasSubstr("has a semicolon at the end"));
  EXPECT_EQ(text("a", KeyRule::strict), "");
}

TEST(UrlTest, FindsThePlaceholdersInOrder) {
  EXPECT_THAT(placeholders("/v2/{proj_id}/x/{env_id}"), ElementsAre("proj_id", "env_id"));
  EXPECT_THAT(placeholders("/v2/{a}{b}/"), ElementsAre("a", "b"));
  EXPECT_THAT(placeholders("/v2/users"), IsEmpty());
}

TEST(UrlTest, ExpandFillsEachPlaceholder) {
  EXPECT_EQ(expand(route, "/v2/{proj_id}/{env_id}/x", {"p", "e f"}, false), "/v2/p/e%20f/x");
  EXPECT_EQ(expand(route, "/v2/{proj_id}/{user_id}", {"{user_id}", "u"}, false),
            "/v2/%7Buser_id%7D/u");
  EXPECT_EQ(expand(route, "/v2/users", {}, false), "/v2/users");
}

TEST(UrlTest, ExpandRefusesAWrongNumberOfKeys) {
  const auto expanded = [](const std::vector<std::string>& keys) {
    static_cast<void>(expand(route, route.path, keys, false));
  };
  EXPECT_THAT([&] { expanded({}); },
              ThrowsMessage<std::logic_error>("list_roles: the path needs 1 keys and got 0"));
  EXPECT_THAT([&] { expanded({"secret", "b"}); },
              ThrowsMessage<std::logic_error>(
                  AllOf(HasSubstr("needs 1 keys and got 2"), Not(HasSubstr("secret")))));
}

TEST(UrlTest, PercentEncodesEachByteThatIsNotUnreserved) {
  std::string all;
  for (int byte = 0; byte < 256; ++byte) all += static_cast<char>(byte);
  const std::string encoded = percent_encode(all);
  EXPECT_EQ(encoded.size(), 66U + (3U * (256U - 66U)));
  EXPECT_THAT(encoded, StartsWith("%00%01"));
  EXPECT_THAT(encoded, HasSubstr("%2C-.%2F0123456789%3A"));
  EXPECT_THAT(encoded, HasSubstr("%5E_%60"));
  EXPECT_THAT(encoded, HasSubstr("%7D~%7F%80"));
}

TEST(UrlTest, WritesAQuery) {
  Query query("list_users");
  EXPECT_EQ(query_text(query), "");
  query.add("search", "a&b=c d+e#%2F").add("empty", "").add_keys("a b", {{"x", "\xC3\xA9"}});
  EXPECT_EQ(query_text(query), "search=a%26b%3Dc%20d%2Be%23%252F&empty=&a%20b=x&a%20b=%C3%A9");
}

}  // namespace
}  // namespace permit::test
