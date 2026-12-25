#include "json/body.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "json/codec.h"

namespace permit::test {
namespace {

using detail::InvalidReply;
using detail::Numbers;
using detail::read_body;
using detail::write_body;
using testing::AllOf;
using testing::HasSubstr;
using testing::Not;
using testing::ThrowsMessage;

std::string nested(std::size_t levels) {
  return std::string(levels, '[') + std::string(levels, ']');
}

/// Returns a value with this many levels of lists.
Json lists(std::size_t levels) {
  Json value(1);
  for (std::size_t level = 0; level < levels; ++level) value = JsonArray{value};
  return value;
}

struct Refused {
  std::string name;
  std::string text;
  std::string problem;
};
std::ostream& operator<<(std::ostream& out, const Refused& refused) { return out << refused.name; }

class ReadBodyTest : public testing::TestWithParam<Refused> {};

TEST_P(ReadBodyTest, RefusesWithATextOfTheSdk) {
  EXPECT_THAT([] { static_cast<void>(read_body(GetParam().text)); },
              ThrowsMessage<InvalidReply>(GetParam().problem));
}

INSTANTIATE_TEST_SUITE_P(
    NotOneValue, ReadBodyTest,
    testing::Values(
        Refused{"NoText", "", "the body is empty"},
        Refused{"ASpace", " ", "the body is not valid JSON at byte 2"},
        Refused{"Html", "<html></html>", "the body is not valid JSON at byte 1"},
        Refused{"TwoValues", "true true", "the body is not valid JSON at byte 9"},
        Refused{"ALetterAfterIt", R"({"allow":true}x)", "the body is not valid JSON at byte 15"},
        Refused{"ASecondObject", R"({"allow":true}{})", "the body is not valid JSON at byte 15"},
        Refused{"Cut", R"({"allow":true)", "the body is not valid JSON at byte 14"},
        Refused{"BadBytesAfterIt", "true\xFF", "the body is not valid JSON at byte 5"},
        Refused{"AByteOrderMark", "\xEF\xBB\xBF{}", "the body starts with a byte order mark"},
        Refused{"ANulByteAfterIt", std::string("{\"allow\":true}\0x", 16),
                "the body holds a NUL byte"},
        Refused{"ANulByteInAText", std::string("\"a\0b\"", 5), "the body holds a NUL byte"}),
    [](const auto& test) { return test.param.name; });

INSTANTIATE_TEST_SUITE_P(
    OtherForms, ReadBodyTest,
    testing::Values(
        Refused{"AComment", R"(/* x */{"allow":true})", "the body is not valid JSON at byte 1"},
        Refused{"ACommaAtTheEnd", R"({"allow":true,})", "the body is not valid JSON at byte 15"},
        Refused{"AnUpperCaseLiteral", R"({"allow":True})", "the body is not valid JSON at byte 10"},
        Refused{"SingleQuotes", "{'allow':true}", "the body is not valid JSON at byte 2"},
        Refused{"NoQuotes", "{allow:true}", "the body is not valid JSON at byte 2"},
        Refused{"NaN", "NaN", "the body is not valid JSON at byte 1"},
        Refused{"ALeadingZero", "01", "the body is not valid JSON at byte 2"},
        Refused{"APlus", "+1", "the body is not valid JSON at byte 1"},
        Refused{"AnOpenFraction", "1.", "the body is not valid JSON at byte 3"},
        Refused{"AnUnknownEscape", R"({"a":"\x"})", "the body is not valid JSON at byte 8"},
        Refused{"ARawLineBreak", "{\"a\":\"\n\"}", "the body is not valid JSON at byte 7"}),
    [](const auto& test) { return test.param.name; });

INSTANTIATE_TEST_SUITE_P(
    BadValues, ReadBodyTest,
    testing::Values(
        Refused{"HalfASurrogatePair", R"({"a":"\ud800"})", "the body is not valid JSON at byte 13"},
        Refused{"ABadByte", "{\"a\":\"\xFF\"}", "the body is not valid JSON at byte 7"},
        Refused{"ALongFormOfUtf8", "{\"a\":\"\xC0\xAF\"}", "the body is not valid JSON at byte 7"},
        Refused{"ASurrogateInUtf8", "{\"a\":\"\xED\xA0\x80\"}",
                "the body is not valid JSON at byte 8"},
        Refused{"ALargeNumber", "1e999", "a number is outside of double"},
        Refused{"ALargeNegativeNumber", "[-1e999]", "a number is outside of double"},
        Refused{"ANameTwice", R"({"allow":true,"allow":true})", "a name is there twice"},
        Refused{"ANameTwiceWithAnEscape", R"({"allow":false,"\u0061llow":true})",
                "a name is there twice"},
        Refused{"ANameTwiceAfterAnObject", R"({"a":{"a":1},"a":null})", "a name is there twice"},
        Refused{"ANameTwiceInsideAList", R"([{"b":[{"a":1,"a":1}]}])", "a name is there twice"},
        Refused{"TooManyLists", nested(221), "more than 220 levels"},
        Refused{"MillionsOfLists", nested(2'000'000), "more than 220 levels"}),
    [](const auto& test) { return test.param.name; });

TEST(BodyTest, NoPieceOfAReplyIsInTheProblem) {
  for (const char* body :
       {R"({"token":"tok_live_abcdef)", R"({"token":"tok_live_abcdef" x)",
        "{\"token\":\"tok_live_abcdef\xFF\"}", R"({"tok_live_abcdef":1,"tok_live_abcdef":2})",
        R"({"token":"tok_live_abcdef","token":"tok_live_abcdef"})", "[10E1000]"}) {
    EXPECT_THAT([&] { static_cast<void>(read_body(body)); },
                ThrowsMessage<InvalidReply>(AllOf(Not(HasSubstr("tok_")), Not(HasSubstr("10E")))));
  }
}

TEST(BodyTest, ReadsEveryKindOfValue) {
  const Json body =
      read_body(R"( {"t":true,"f":false,"n":null,"s":"\u0000\ud83d\ude00é","l":[]} )");
  const JsonObject& members = body.as_object();
  EXPECT_TRUE(members.at("t").as_bool());
  EXPECT_FALSE(members.at("f").as_bool());
  EXPECT_TRUE(members.at("n").is_null());
  EXPECT_EQ(members.at("s").as_string(), std::string("\0\xF0\x9F\x98\x80\xC3\xA9", 7));
  EXPECT_TRUE(members.at("l").as_array().empty());
  EXPECT_EQ(members.size(), 5U);
}

TEST(BodyTest, TheSameNameInTwoObjectsIsFine) {
  EXPECT_EQ(read_body(R"([{"a":1},{"a":{"a":2}}])").dump(), R"([{"a":1},{"a":{"a":2}}])");
}

TEST(BodyTest, KeepsTheDigitsOfEachNumber) {
  const Json body = read_body(
      "[9007199254740993,18446744073709551615,-9223372036854775808,"
      "999999999999999999999999999999,1.50,1e20,1E+2,0.1234567890123456789,1e-400,-0]");
  std::vector<std::string> digits;
  for (const Json& number : body.as_array()) digits.push_back(number.number_text());
  EXPECT_THAT(digits,
              testing::ElementsAre("9007199254740993", "18446744073709551615",
                                   "-9223372036854775808", "999999999999999999999999999999", "1.50",
                                   "1e20", "1E+2", "0.1234567890123456789", "1e-400", "0"));
}

TEST(BodyTest, Reads220Levels) { EXPECT_EQ(read_body(nested(220)).dump(), nested(220)); }

TEST(BodyTest, AValueOfTheCallerFitsIntoAReplyThatHoldsIt) {
  const std::string value = Json::parse(nested(200)).dump();
  EXPECT_NO_THROW(
      static_cast<void>(read_body(R"({"data":[{"user":{"attributes":)" + value + "}}]}")));
}

TEST(BodyTest, WritesNamesInTheirOrder) {
  EXPECT_EQ(write_body("create_user", JsonObject{{"key", "a|b"}, {"attributes", JsonObject{}}},
                       Numbers::stored),
            R"({"attributes":{},"key":"a|b"})");
}

TEST(BodyTest, WriteNamesTheFieldAndNotTheValue) {
  const auto writing = [](const Json& body) {
    return [body] { static_cast<void>(write_body("create_user", body, Numbers::stored)); };
  };
  EXPECT_THAT(
      writing(JsonObject{{"attributes", JsonObject{{"name", "private\xFF"}}}}),
      ThrowsMessage<std::invalid_argument>("create_user: attributes.name is not valid UTF-8"));
  EXPECT_THAT(
      writing(JsonObject{{"attributes", JsonObject{{"private\xFF", 1}}}}),
      ThrowsMessage<std::invalid_argument>("create_user: a name in attributes is not valid UTF-8"));
  EXPECT_THAT(writing(JsonArray{1, JsonObject{{"key", JsonArray{"a", "\xC3"}}}}),
              ThrowsMessage<std::invalid_argument>("create_user: [1].key[1] is not valid UTF-8"));
  EXPECT_THAT(writing("\xC3"),
              ThrowsMessage<std::invalid_argument>("create_user: the value is not valid UTF-8"));
  EXPECT_THAT(
      writing(JsonObject{{"\xC3", 1}}),
      ThrowsMessage<std::invalid_argument>("create_user: a name in the value is not valid UTF-8"));
  EXPECT_THAT(writing(JsonObject{{"a\nb", "\xC3"}}),
              ThrowsMessage<std::invalid_argument>("create_user: a b is not valid UTF-8"));
}

TEST(BodyTest, WritesTheTextOfAnyCharacter) {
  EXPECT_EQ(write_body("x", std::string("\0\xED\x9F\xBF\xEE\x80\x80\xF4\x8F\xBF\xBF", 11),
                       Numbers::stored),
            "\"\\u0000\xED\x9F\xBF\xEE\x80\x80\xF4\x8F\xBF\xBF\"");
}

TEST(BodyTest, StoresNumbersOf64Bits) {
  for (const char* number :
       {"0", "-9223372036854775808", "9223372036854775808", "18446744073709551615", "0.1", "1e3",
        "1.5e-07", "1e-400", "18446744073709549568.0", "-9223372036854774784.0"}) {
    EXPECT_EQ(write_body("create_tenant", Json::parse(number), Numbers::stored), number);
  }
  for (const char* number :
       {"18446744073709551616", "-9223372036854775809", "1e20", "-1e19", "18446744073709551616.0",
        "-9223372036854775808.0", "999999999999999999999999999999"}) {
    EXPECT_THAT(
        [&] {
          const Json body(JsonObject{{"attributes", JsonObject{{"n", Json::parse(number)}}}});
          static_cast<void>(write_body("create_tenant", body, Numbers::stored));
        },
        ThrowsMessage<std::invalid_argument>("create_tenant: attributes.n is outside of -2^63 to "
                                             "2^64-1. Send a larger number as a text"))
        << number;
    EXPECT_EQ(write_body("check", Json::parse(number), Numbers::any), number);
  }
}

TEST(BodyTest, Writes200Levels) {
  EXPECT_NO_THROW(static_cast<void>(
      write_body("create_user", JsonObject{{"attributes", lists(199)}}, Numbers::stored)));
  EXPECT_THAT(
      [] {
        const Json body(JsonObject{{"key", "a"}, {"attributes", lists(200)}});
        static_cast<void>(write_body("create_user", body, Numbers::stored));
      },
      ThrowsMessage<std::invalid_argument>("create_user: attributes is too deep. At most 200 "
                                           "levels of lists and objects are possible"));
}

}  // namespace
}  // namespace permit::test
