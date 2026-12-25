#include "conformance/values.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include <permit/models.h>

#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::HasSubstr;
using testing::Pair;
using testing::ThrowsMessage;

constexpr std::int64_t largest = std::numeric_limits<std::int64_t>::max();
constexpr std::int64_t smallest = std::numeric_limits<std::int64_t>::min();

nlohmann::json parsed(const std::string& text) { return nlohmann::json::parse(text); }

template <class T>
T argument(const std::string& json) {
  return Argument<T>::read(parsed(json));
}

template <class T>
void expect_typed(const std::vector<std::string>& texts) {
  for (const std::string& json : texts) {
    EXPECT_THAT([&] { static_cast<void>(argument<T>(json)); }, ThrowsMessage<Unsupported>("typed"))
        << json;
  }
}

template <class T>
void expect_usage_error(const std::string& json, const std::string& problem) {
  EXPECT_THAT([&] { static_cast<void>(argument<T>(json)); },
              ThrowsMessage<UsageError>(HasSubstr(problem)))
      << json;
}

// Arguments

TEST(ArgumentTest, ReadsBasicValues) {
  EXPECT_EQ(argument<std::string>(R"("anna")"), "anna");
  EXPECT_EQ(argument<Secret>(R"("t0ken")"), Secret("t0ken"));
  EXPECT_TRUE(argument<bool>("true"));
  EXPECT_EQ(argument<std::int64_t>("-7"), -7);
  EXPECT_THAT(argument<std::vector<std::string>>(R"(["b","a"])"), ElementsAre("b", "a"));
  EXPECT_THAT((argument<std::map<std::string, bool>>(R"({"a":true})")),
              ElementsAre(Pair("a", true)));
  EXPECT_EQ(argument<SearchOperator>(R"("new one")").value(), "new one");
}

TEST(ArgumentTest, AValueOfAnotherTypeCannotBeWrittenInCpp) {
  expect_typed<std::string>({"null", "1", "true", "[]", "{}", R"({"$int":"1"})"});
  expect_typed<bool>({"null", "1", R"("true")"});
  expect_typed<std::int64_t>({"null", "1.0", "true", R"("1")", "9223372036854775808",
                              R"({"$int":"9223372036854775808"})", R"({"$float":"1.0"})"});
  expect_typed<std::vector<std::string>>({"null", R"("a")", "{}", R"([1])"});
  expect_typed<std::map<std::string, bool>>({"null", "[]", R"({"a":1})", R"({"$int":"1"})"});
  expect_typed<JsonObject>({"null", "[]", R"("a")"});
  expect_typed<Timestamp>({"null", "1", R"("yesterday")"});
}

TEST(ArgumentTest, ReadsMarks) {
  EXPECT_EQ(argument<std::string>(R"({"$bytes":"Zmlu7aCA"})"), "fin\xED\xA0\x80");
  EXPECT_EQ(argument<std::string>(R"({"$bytes":"/w=="})"), "\xFF");
  EXPECT_EQ(argument<std::string>(R"({"$bytes":""})"), "");
  EXPECT_EQ(argument<std::int64_t>(R"({"$int":"9223372036854775807"})"), largest);
  EXPECT_EQ(argument<std::int64_t>(R"({"$int":"-9223372036854775808"})"), smallest);
}

TEST(ArgumentTest, AnUnknownMarkIsAMistake) {
  expect_usage_error<std::string>(R"({"$text":"a"})", "there is no mark $text");
  expect_usage_error<std::vector<bool>>(R"({"$text":"a"})", "there is no mark $text");
  expect_usage_error<Json>(R"({"a":[{"$text":"a"}]})", "there is no mark $text");
  expect_usage_error<Secret>(R"({"$secret":"api_key"})", "$secret needs its text in its place");
  expect_usage_error<Json>(R"({"$int":1})", "$int needs a text");
  expect_usage_error<Json>(R"({"$int":"1.5"})", "$int needs digits");
  expect_usage_error<Json>(R"({"$int":"1-"})", "$int needs digits");
  expect_usage_error<Json>(R"({"$float":"one"})", "$float needs a number");
  expect_usage_error<Json>(R"({"$data":1})", "$data needs an object");
  expect_usage_error<std::string>(R"({"$bytes":"a b"})", "$bytes needs Base64");
}

TEST(ArgumentTest, ReadsJsonAtAnyDepth) {
  const Json json = argument<Json>(
      R"({"a":[null,true,"x",-1,0.5,{"$int":"18446744073709551615"},{"$float":"1e20"}],"b":{}})");
  const JsonArray& items = json.as_object().at("a").as_array();
  ASSERT_EQ(items.size(), 7U);
  EXPECT_TRUE(items[0].is_null());
  EXPECT_EQ(items[1], Json(true));
  EXPECT_EQ(items[2], Json("x"));
  EXPECT_EQ(items[3], Json(-1));
  EXPECT_EQ(items[4], Json(0.5));
  EXPECT_EQ(items[5].as_uint64(), std::numeric_limits<std::uint64_t>::max());
  EXPECT_EQ(items[6], Json(1e20));
  EXPECT_EQ(json.as_object().at("b"), Json(JsonObject{}));
}

TEST(ArgumentTest, ANumberOfAnySizeKeepsItsDigits) {
  const std::string digits = "123456789012345678901234567890";
  EXPECT_EQ(argument<Json>(R"({"$int":")" + digits + R"("})").number_text(), digits);
}

TEST(ArgumentTest, ANumberThatIsNotFiniteReachesTheSdk) {
  for (const char* text : {"nan", "inf", "-inf"}) {
    EXPECT_THROW(static_cast<void>(argument<Json>(R"({"$float":")" + std::string(text) + R"("})")),
                 std::invalid_argument);
  }
}

TEST(ArgumentTest, NamesInDataAreNoMarks) {
  const auto object = argument<JsonObject>(R"({"$data":{"$int":"a"}})");
  EXPECT_THAT(object, ElementsAre(Pair("$int", Json("a"))));
  EXPECT_EQ(argument<Json>(R"({"$data":{"$secret":{"$int":"1"}}})"),
            Json(JsonObject{{"$secret", 1U}}));
  EXPECT_THAT(argument<JsonObject>(R"({"$a":1,"b":2})"),
              ElementsAre(Pair("$a", Json(1)), Pair("b", Json(2))));
}

TEST(ArgumentTest, ReadsTheCredentialOfAProxy) {
  EXPECT_EQ(argument<ProxyConfigSecret>(R"("anna:pw")"), ProxyConfigSecret::stored("anna:pw"));
  EXPECT_EQ(argument<ProxyConfigSecret>(R"("anna:pw")").mechanism(), std::nullopt);
  EXPECT_EQ(argument<ProxyConfigSecret>(R"({"X-Key":"k3y"})"),
            ProxyConfigSecret::headers({{"X-Key", "k3y"}}));
  expect_typed<ProxyConfigSecret>({"1", "[]"});
}

// Times

struct Time {
  std::string text;
  std::int64_t micros;
};

std::ostream& operator<<(std::ostream& out, const Time& time) { return out << time.text; }

class WireTimeTest : public testing::TestWithParam<Time> {};

TEST_P(WireTimeTest, IsReadAndWritten) {
  const Timestamp expected{std::chrono::microseconds(GetParam().micros)};
  EXPECT_EQ(argument<Timestamp>('"' + GetParam().text + '"'), expected);
  const nlohmann::json written = Returned<Timestamp>::write(expected);
  EXPECT_EQ(Argument<Timestamp>::read(written), expected) << written;
}

// The numbers are those of Python's datetime.
INSTANTIATE_TEST_SUITE_P(Times, WireTimeTest,
                         testing::Values(Time{"1970-01-01T00:00:00Z", 0},
                                         Time{"2026-01-02T03:04:05Z", 1'767'323'045'000'000},
                                         Time{"2026-01-02T03:04:05", 1'767'323'045'000'000},
                                         Time{"2026-01-02T05:04:05+02:00", 1'767'323'045'000'000},
                                         Time{"2026-01-01T21:34:05-05:30", 1'767'323'045'000'000},
                                         Time{"2026-01-02T03:04:05.123456Z", 1'767'323'045'123'456},
                                         Time{"2026-01-02T03:04:05.9Z", 1'767'323'045'900'000},
                                         Time{"2000-02-29T23:59:59.999999Z", 951'868'799'999'999},
                                         Time{"2100-03-01T00:00:00Z", 4'107'542'400'000'000},
                                         Time{"1969-12-31T23:59:59.999999Z", -1},
                                         Time{"1900-01-01T00:00:00Z", -2'208'988'800'000'000},
                                         Time{"0001-01-01T00:00:00Z", -62'135'596'800'000'000}));

TEST(WireTimeFormTest, IsWrittenWithAllDigitsInUtc) {
  EXPECT_EQ(Returned<Timestamp>::write(Timestamp(std::chrono::microseconds(1'767'323'045'000'012))),
            "2026-01-02T03:04:05.000012Z");
  EXPECT_EQ(Returned<Timestamp>::write(Timestamp(std::chrono::microseconds(-1))),
            "1969-12-31T23:59:59.999999Z");
}

TEST(WireTimeFormTest, RefusesWhatIsNoTime) {
  expect_typed<Timestamp>({R"("2026-01-02")", R"("2026-13-02T00:00:00Z")",
                           R"("2026-02-29T00:00:00Z")", R"("2026-01-02T24:00:00Z")",
                           R"("2026-01-02T00:00:00.Z")", R"("2026-01-02T00:00:00.1234567Z")",
                           R"("2026-01-02T00:00:00+0200")", R"("2026-01-02 00:00:00Z")",
                           R"("2026-01-02T00:00:00z")", R"("")"});
}

// The fields of a model

TEST(FieldsOfTest, ReadsAModel) {
  const auto user = argument<UserUpdate>(R"({"email":null,"first_name":"Anna"})");
  EXPECT_TRUE(user.email.is_null());
  EXPECT_EQ(user.first_name.value(), "Anna");
  EXPECT_FALSE(user.last_name.is_set());
}

TEST(FieldsOfTest, WhatCppCannotSayIsTyped) {
  expect_typed<UserCreate>({"{}", R"({"key":null})", R"({"key":"a","email":null})", "[]"});
}

TEST(FieldsOfTest, AFieldThatNobodyReadIsAMistake) {
  expect_usage_error<UserCreate>(R"({"key":"a","mail":"b"})", "UserCreate has no field mail");
}

// Results

TEST(ReturnedTest, WritesAModelWithTheNamesOfTheApi) {
  RelationshipTupleRead tuple;
  tuple.object_key = "document:1";
  const nlohmann::json json = Returned<RelationshipTupleRead>::write(tuple);
  EXPECT_EQ(json.at("object"), "document:1");
  EXPECT_FALSE(json.contains("object_id"));
  EXPECT_EQ(json.at("created_at"), "1970-01-01T00:00:00.000000Z");
}

TEST(ReturnedTest, ACredentialSaysThatItIsOne) {
  ProxyConfigRead config;
  config.secret = ProxyConfigSecret::bearer("t0ken");
  EXPECT_EQ(Returned<ProxyConfigRead>::write(config).at("secret"),
            parsed(R"({"$secret_value":"t0ken"})"));
  config.secret = ProxyConfigSecret::headers({{"X-Key", "k3y"}});
  EXPECT_EQ(Returned<ProxyConfigRead>::write(config).at("secret"),
            parsed(R"({"X-Key":{"$secret_value":"k3y"}})"));
}

TEST(ReturnedTest, AWholeNumberKeepsItsDigits) {
  EXPECT_EQ(Returned<std::int64_t>::write(9'007'199'254'740'991).dump(), "9007199254740991");
  EXPECT_EQ(Returned<std::int64_t>::write(largest), parsed(R"({"$int":"9223372036854775807"})"));
  EXPECT_EQ(Returned<std::int64_t>::write(smallest), parsed(R"({"$int":"-9223372036854775808"})"));
}

TEST(ReturnedTest, ANumberInJsonKeepsItsDigits) {
  const std::vector<std::pair<std::string, std::string>> numbers = {
      {"7", "7"},
      {"-9007199254740991", "-9007199254740991"},
      {"9007199254740992", R"({"$int":"9007199254740992"})"},
      {"123456789012345678901234567890", R"({"$int":"123456789012345678901234567890"})"},
      {"0.1", "0.1"},
      {"1.5e-07", "1.5e-07"},
      {"1.0", R"({"$float":"1.0"})"},
      {"-0.0", R"({"$float":"-0.0"})"},
      {"1e20", R"({"$float":"1e20"})"},
      {"0.10000000000000000001", R"({"$float":"0.10000000000000000001"})"}};
  for (const auto& [text, expected] : numbers) {
    EXPECT_EQ(Returned<Json>::write(Json::parse(text)).dump(), expected);
  }
}

TEST(ReturnedTest, AnObjectThatLooksLikeAMarkIsData) {
  const Json json = JsonObject{{"$int", JsonArray{JsonObject{{"$a", 1}}, nullptr, true, "x"}}};
  EXPECT_EQ(Returned<Json>::write(json),
            parsed(R"({"$data":{"$int":[{"$data":{"$a":1}},null,true,"x"]}})"));
  EXPECT_EQ(Returned<JsonObject>::write(JsonObject{{"$a", 1}, {"b", 2}}),
            parsed(R"({"$a":1,"b":2})"));
  const std::map<std::string, std::string> headers{{"$a", "b"}};
  EXPECT_EQ((Returned<std::map<std::string, std::string>>::write(headers)),
            parsed(R"({"$data":{"$a":"b"}})"));
}

TEST(ReturnedTest, APageHasItsCountsIfTheApiGaveThem) {
  Page<UserRole> page;
  EXPECT_EQ(Returned<Page<UserRole>>::write(page), parsed(R"({"items":[]})"));
  page.items.push_back(UserRole{"admin", "acme"});
  page.total_count = 3;
  page.page_count = 2;
  EXPECT_EQ(
      Returned<Page<UserRole>>::write(page),
      parsed(R"({"items":[{"role":"admin","tenant":"acme"}],"page_count":2,"total_count":3})"));
}

TEST(PrintedTest, IsEmptyForATypeThatDoesNotPrint) {
  EXPECT_EQ(printed(Secret("t0ken")), "");
  EXPECT_EQ(printed(UserCreate("anna")), "UserCreate{key=anna}");
  EXPECT_EQ(printed(std::vector<UserRole>{UserRole{"a", "b"}, UserRole{"c", "d"}}),
            "UserRole{role=a, tenant=b}\nUserRole{role=c, tenant=d}\n");
}

}  // namespace
}  // namespace permit::test
