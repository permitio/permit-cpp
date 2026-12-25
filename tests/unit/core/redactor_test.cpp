#include "core/redactor.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::Call;
using detail::Redactor;
using detail::Resend;
using detail::Route;
using detail::secrets_of;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;

constexpr const char* key = "canary-canary-canary";

struct Text {
  std::string name;
  std::string text;
  std::string cleaned;
};
std::ostream& operator<<(std::ostream& out, const Text& text) { return out << text.name; }

class CleanTest : public testing::TestWithParam<Text> {};

TEST_P(CleanTest, HidesCredentialsAndNothingElse) {
  const Redactor redactor({key});
  EXPECT_EQ(redactor.clean(GetParam().text), GetParam().cleaned);
  EXPECT_EQ(redactor.clean(GetParam().cleaned), GetParam().cleaned);
}

INSTANTIATE_TEST_SUITE_P(
    Redactor, CleanTest,
    testing::Values(
        Text{"TheKey", "bad key canary-canary-canary!", "bad key [REDACTED]!"},
        Text{"TheKeyTwice", "canary-canary-canarycanary-canary-canary", "[REDACTED][REDACTED]"},
        Text{"AnyPermitKey", "another permit_key_AbC-1_2 here", "another [REDACTED] here"},
        Text{"OnlyTheStartOfAPermitKey", "permit_key_ is a start", "permit_key_ is a start"},
        Text{"ABearerToken", "invalid header value Bearer abc then",
             "invalid header value Bearer [REDACTED] then"},
        Text{"TwoSchemes", "bearer Basic abc then", "bearer [REDACTED] then"},
        Text{"TheWordBearer", "the bearer token is not valid",
             "the bearer [REDACTED] is not valid"},
        Text{"BearerInAWord", "the_bearer abc, forbearer abc", "the_bearer abc, forbearer abc"},
        Text{"BearerAtTheEnd", "a bearer", "a bearer"},
        Text{"TheWordToken", "the token is not valid", "the token is not valid"},
        Text{"TheWordBasic", "basic access was denied", "basic access was denied"},
        Text{"AName", "user alice was not found", "user alice was not found"},
        Text{"OtherLanguages", "\xC3\x9Cser \xE5\xAF\x86 \xF0\x9F\x98\x80",
             "\xC3\x9Cser \xE5\xAF\x86 \xF0\x9F\x98\x80"}),
    [](const auto& test) { return test.param.name; });

INSTANTIATE_TEST_SUITE_P(
    Authorization, CleanTest,
    testing::Values(
        Text{"Bearer", "Authorization: Bearer abc.def then", "Authorization: [REDACTED] then"},
        Text{"Basic", "AUTHORIZATION: Basic dXNlcjpwYXNz then", "AUTHORIZATION: [REDACTED] then"},
        Text{"Token", "Authorization: Token abc.def then", "Authorization: [REDACTED] then"},
        Text{"ApiKey", "authorization=Api-Key abc then", "authorization=[REDACTED] then"},
        Text{"ApiKeyInOneWord", "authorization = ApiKey abc then",
             "authorization = [REDACTED] then"},
        Text{"NoScheme", "authorization=abc then", "authorization=[REDACTED] then"},
        Text{"OnlyAScheme", "Authorization: Bearer", "Authorization: [REDACTED]"},
        Text{"SchemeAndAComma", "Authorization: Bearer , x", "Authorization: [REDACTED] , x"},
        Text{"TheKey", "Authorization: canary-canary-canary-more then",
             "Authorization: [REDACTED] then"},
        Text{"Json", R"({"authorization": ["Basic dXNlcjpwYXNz"]})",
             R"({"authorization": ["[REDACTED]"]})"},
        Text{"JsonWithoutSpaces", R"({"Proxy-Authorization":"abc","a":"b"})",
             R"({"Proxy-Authorization":"[REDACTED]","a":"b"})"},
        Text{"SingleQuotes", "{'authorization': 'Basic dXNlcjpwYXNz'}",
             "{'authorization': '[REDACTED]'}"},
        Text{"NoValue", "authorization: ", "authorization:"},
        Text{"OnlyTheWord", "authorization failed: x", "authorization failed: x"}),
    [](const auto& test) { return test.param.name; });

TEST(RedactorTest, HidesEveryFormOfASecret) {
  const Redactor redactor({"pass\n\"w\xC3\xB6rd\"/1"});
  EXPECT_EQ(redactor.clean("a pass\n\"w\xC3\xB6rd\"/1 b"), "a [REDACTED] b");
  // Not in the macro: the preprocessor of Visual C++ makes a wrong text of these backslashes there.
  const std::string escaped = R"(a pass\n\"wörd\"/1 b)";
  EXPECT_EQ(redactor.clean(escaped), "a [REDACTED] b");
  EXPECT_EQ(redactor.clean("a pass%0A%22w%C3%B6rd%22%2F1 b"), "a [REDACTED] b");
  EXPECT_EQ(redactor.clean("a pass \"w\xC3\xB6rd\"/1 b"), "a [REDACTED] b");
}

TEST(RedactorTest, HidesASecretThatIsWholeOnlyOnOneLine) {
  const Redactor redactor({"my pass word", "a\r\n\tb"});
  for (const char* text :
       {"is my\npass word", "is my pass\r\nword", "is my\tpass\xE2\x80\xA8word", "is a\n\nb"}) {
    EXPECT_EQ(redactor.clean(text), "is [REDACTED]");
  }
}

TEST(RedactorTest, HidesTheLongestSecretFirst) {
  EXPECT_EQ(Redactor({"abc", "abcdef"}).clean("x abcdef y abcd"), "x [REDACTED] y [REDACTED]d");
}

TEST(RedactorTest, AShortSecretDoesNotChangeAMark) {
  const Redactor redactor({"E", "]"});
  const std::string cleaned = redactor.clean("REST [x]");
  EXPECT_EQ(cleaned, "R[REDACTED]ST [x[REDACTED]");
  EXPECT_EQ(redactor.clean(cleaned), cleaned);
}

TEST(RedactorTest, IgnoresABlankSecret) {
  EXPECT_EQ(Redactor({"", " ", "\n", std::string(1, '\0')}).clean("a b\nc"), "a b c");
}

TEST(RedactorTest, ASecretThatIsNotUtf8LeavesValidText) {
  EXPECT_EQ(Redactor({"\xA9x"}).clean("caf\xC3\xA9x"), "caf\xC3\xA9x");
  EXPECT_EQ(Redactor({"ab\xFF"}).clean("is ab\xFF."), "is [REDACTED].");
}

TEST(RedactorTest, KeepsTextOnOneLineWithoutSpacesAtItsEnds) {
  EXPECT_EQ(Redactor({}).clean("\n a\r\nb\xE2\x80\xA8"
                               "c\x1B[31m \n"),
            "a b c [31m");
  EXPECT_EQ(Redactor({}).clean(""), "");
}

TEST(RedactorTest, CutsALongTextAfterItHidTheSecrets) {
  const Redactor redactor({key});
  const std::string cut = redactor.clean(std::string(1010, 'x') + key + std::string(100, 'y'));
  EXPECT_EQ(cut.size(), 1024U);
  EXPECT_THAT(cut, Not(HasSubstr("canary")));
  EXPECT_EQ(redactor.clean(std::string(1024, 'x')), std::string(1024, 'x'));
  EXPECT_EQ(redactor.clean(std::string(1025, 'x')), std::string(1021, 'x') + "...");
}

TEST(RedactorTest, CutsBetweenCharacters) {
  const std::string emoji = "\xF0\x9F\x98\x80";
  for (std::size_t before = 1014; before < 1022; ++before) {
    const std::string cleaned =
        Redactor({}).clean(std::string(before, 'x') + emoji + std::string(20, 'y'));
    EXPECT_TRUE(Json::parse(Json(cleaned).dump()).as_string().size() <= 1024) << before;
  }
  EXPECT_EQ(Redactor({}).clean(std::string(1018, 'x') + emoji + std::string(20, 'y')),
            std::string(1018, 'x') + "...");
}

Json cleaned(const Redactor& redactor, const std::string& json) {
  return redactor.clean_json(Json::parse(json));
}

TEST(RedactorJsonTest, CleansEachTextAndName) {
  const Redactor redactor({"pw7", "1234567"});
  EXPECT_EQ(cleaned(redactor,
                    R"({"pw7": "is pw7", "n": 1234567, "m": 5, "Authorization": {"a": "opaque"},
                           "b": ["Bearer opaque", null, true]})")
                .dump(),
            R"({"Authorization":"[REDACTED]","[REDACTED]":"is [REDACTED]",)"
            R"("b":["Bearer [REDACTED]",null,true],"m":5,"n":"[REDACTED]"})");
}

TEST(RedactorJsonTest, HidesTheValueOfANameOfACredential) {
  for (const char* name :
       {"Authorization", "authorization ", "HTTP_AUTHORIZATION", "Proxy-Authorization",
        "Authorization:", "'Authorization'", "Authorization\\u0000"}) {
    const std::string json = std::string(R"({")") + name + R"(": "opaque"})";
    EXPECT_THAT(cleaned(Redactor({}), json).dump(), Not(HasSubstr("opaque"))) << name;
  }
  EXPECT_EQ(cleaned(Redactor({}), R"({"authorizations": "a", "authorization2": "b"})").dump(),
            R"({"authorization2":"b","authorizations":"a"})");
}

TEST(RedactorJsonTest, HidesASecretInEachFormOfANumber) {
  const Redactor redactor({"1234567000"});
  for (const char* number :
       {"1234567000", "-1234567000", "1234567000.0", "1234567000.50", "1.234567E9", "1.234567e+9",
        "0.1234567e10", "91234567000", "12345670001234567000123", "1234567000e50", "1234567e3",
        "1234.567e6"}) {
    EXPECT_EQ(cleaned(redactor, number), Json("[REDACTED]")) << number;
  }
  for (const char* number : {"1234567", "1.234567e8", "1.234567e-9", "0.5", "1e300"}) {
    EXPECT_EQ(cleaned(redactor, number), Json::parse(number)) << number;
  }
}

TEST(RedactorJsonTest, AValueThatIsTooLargeIsNull) {
  const Redactor redactor({});
  const std::string text(63'000, 'x');
  EXPECT_FALSE(redactor.clean_json(Json(text)).is_null());
  EXPECT_TRUE(redactor.clean_json(Json(JsonArray{text, text})).is_null());
  EXPECT_TRUE(redactor.clean_json(Json(JsonObject{{text, 1}, {text + "y", 1}})).is_null());
  EXPECT_TRUE(redactor.clean_json(Json(JsonArray(40'000, Json(1)))).is_null());
  EXPECT_FALSE(redactor.clean_json(Json(JsonArray(10'000, Json(1)))).is_null());
}

TEST(RedactorJsonTest, AValueThatIsTooDeepIsNull) {
  const auto lists = [](std::size_t levels) {
    return std::string(levels, '[') + "1" + std::string(levels, ']');
  };
  const Redactor redactor({});
  EXPECT_EQ(cleaned(redactor, lists(50)).dump(), lists(50));
  EXPECT_TRUE(cleaned(redactor, lists(51)).is_null());
  EXPECT_FALSE(cleaned(redactor, "[" + lists(49) + "," + lists(49) + "]").is_null());
}

/// A search that starts again at each place would need minutes for them.
TEST(RedactorTest, CleansAHostileTextInAShortTime) {
  const auto repeat = [](const std::string& part) {
    std::string text;
    while (text.size() < std::size_t{1} << 18) text += part;
    return text;
  };
  const std::string spaces(250'000, ' ');
  const Redactor redactor({"s3", "s", key});
  for (const std::string& text :
       {"bearer" + spaces + "\"", "authorization" + spaces + "x", "authorization:" + spaces + "\"",
        "authorization:" + std::string(250'000, '\'') + ",", "authorization: token" + spaces + ",",
        repeat("bearer "), repeat("authorization: "), repeat("authorization"), repeat("s3"),
        repeat("\n"), repeat("permit_key_ "), repeat("canary-canary-canar")}) {
    const auto start = std::chrono::steady_clock::now();
    EXPECT_LE(redactor.clean(text).size(), 1024U);
    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(5))
        << text.substr(0, 20);
  }
}

constexpr Route route{"assign", "POST", "/x", "", Resend::never, false, false};

TEST(SecretsOfTest, TakesTheSecretsOfTheClientAndOfTheCall) {
  Call call = Call::to_api(route);
  EXPECT_THAT(secrets_of(call, {}), IsEmpty());
  call.bearer = Secret("token-1");
  call.secrets = {Secret("s"), Secret("")};
  EXPECT_THAT(secrets_of(call, {"own", "u"}), ElementsAre("own", "u", "token-1", "s"));
}

TEST(SecretsOfTest, APossibleSecretHasEightBytes) {
  Call call = Call::to_api(route);
  call.possible_secrets = {"1", "7letter", "8letters", "application/json"};
  EXPECT_THAT(secrets_of(call, {}), ElementsAre("8letters", "application/json"));
}

TEST(SecretsOfTest, ThePartAfterASchemeIsASecretToo) {
  Call call = Call::to_api(route);
  call.secrets = {Secret("Bearer a"), Secret(" basic  b c "), Secret("Token\tx"), Secret("My key")};
  EXPECT_THAT(secrets_of(call, {}),
              ElementsAre("Bearer a", "a", " basic  b c ", "b c", "Token\tx", "x", "My key"));
  call.secrets.clear();
  call.possible_secrets = {"Bearer 7letter", "Bearer 8letters"};
  EXPECT_THAT(secrets_of(call, {}), ElementsAre("Bearer 7letter", "Bearer 8letters", "8letters"));
}

}  // namespace
}  // namespace permit::test
