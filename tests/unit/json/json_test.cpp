#include <permit/json.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <clocale>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace permit::test {
namespace {

using testing::AllOf;
using testing::HasSubstr;
using testing::Not;
using testing::ThrowsMessage;

constexpr double infinity = std::numeric_limits<double>::infinity();

/// Sets a locale with a comma in decimal numbers, and sets the old one again at the end.
// NOLINTBEGIN(concurrency-mt-unsafe): a test has one thread
class CommaLocale {
 public:
  CommaLocale()
      : before_(std::setlocale(LC_ALL, nullptr)),
        is_set_(std::setlocale(LC_ALL, "de_DE.UTF-8") != nullptr ||
                std::setlocale(LC_ALL, "de-DE.UTF-8") != nullptr) {}
  CommaLocale(const CommaLocale&) = delete;
  CommaLocale& operator=(const CommaLocale&) = delete;
  ~CommaLocale() { static_cast<void>(std::setlocale(LC_ALL, before_.c_str())); }

  [[nodiscard]] bool is_set() const { return is_set_; }

 private:
  std::string before_;
  bool is_set_;
};
// NOLINTEND(concurrency-mt-unsafe)

TEST(JsonTest, BracesWithANameAndAValueAreAMember) {
  const JsonObject one = {{"owner", "anna"}};
  EXPECT_EQ(Json(one).dump(), R"({"owner":"anna"})");
  const JsonObject two = {{"a", "b"}, {"c", "d"}};
  EXPECT_EQ(Json(two).dump(), R"({"a":"b","c":"d"})");
}

TEST(JsonTest, AListAndAnObjectInsideHaveTheirTypeNames) {
  const Json value(JsonObject{{"tags", JsonArray{"a"}},
                              {"owner", JsonObject{{"team", "core"}}},
                              {"none", nullptr},
                              {"active", true}});
  EXPECT_EQ(value.dump(), R"({"active":true,"none":null,"owner":{"team":"core"},"tags":["a"]})");
}

// Without the Json in the middle, compilers do not agree.
TEST(JsonTest, AListWithOneListKeepsBothLevels) {
  EXPECT_EQ(Json(JsonArray{Json(JsonArray{1, 2})}).dump(), "[[1,2]]");
  const JsonObject member = {{"points", JsonArray{Json(JsonArray{})}}};
  EXPECT_EQ(Json(member).dump(), R"({"points":[[]]})");
}

TEST(JsonTest, TypeSaysWhatTheValueIs) {
  EXPECT_EQ(Json().type(), Json::Type::null);
  EXPECT_EQ(Json(nullptr).type(), Json::Type::null);
  EXPECT_EQ(Json(false).type(), Json::Type::boolean);
  EXPECT_EQ(Json(0).type(), Json::Type::number);
  EXPECT_EQ(Json(0.5).type(), Json::Type::number);
  EXPECT_EQ(Json("a").type(), Json::Type::string);
  EXPECT_EQ(Json(std::string_view("a")).type(), Json::Type::string);
  EXPECT_EQ(Json(std::string("a")).type(), Json::Type::string);
  EXPECT_EQ(Json(JsonArray{}).type(), Json::Type::array);
  EXPECT_EQ(Json(JsonObject{}).type(), Json::Type::object);
  EXPECT_TRUE(Json().is_null());
  EXPECT_FALSE(Json(false).is_null());
}

TEST(JsonTest, IntegersKeepEachDigit) {
  EXPECT_EQ(Json(std::numeric_limits<std::uint64_t>::max()).number_text(), "18446744073709551615");
  EXPECT_EQ(Json(std::numeric_limits<std::int64_t>::min()).number_text(), "-9223372036854775808");
  EXPECT_EQ(Json(std::int64_t{9007199254740993}).number_text(), "9007199254740993");
  EXPECT_EQ(Json(std::int8_t{-3}).number_text(), "-3");
}

TEST(JsonTest, DoublesHaveTheShortestText) {
  EXPECT_EQ(Json(0.1).number_text(), "0.1");
  EXPECT_EQ(Json(100.0).number_text(), "100.0");
  EXPECT_EQ(Json(1e20).number_text(), "1e+20");
  EXPECT_EQ(Json(-1.5e-7).number_text(), "-1.5e-07");
  EXPECT_EQ(Json(-0.0).number_text(), "-0.0");
}

TEST(JsonTest, RefusesADoubleThatIsNotFinite) {
  for (const double value : {std::nan(""), infinity, -infinity}) {
    EXPECT_THROW(static_cast<void>(Json(value)), std::invalid_argument);
  }
}

TEST(JsonTest, RefusesANullPointer) {
  const char* const text = nullptr;
  EXPECT_THROW(static_cast<void>(Json(text)), std::invalid_argument);
}

TEST(JsonTest, GivesItsValue) {
  EXPECT_TRUE(Json(true).as_bool());
  EXPECT_FALSE(Json(false).as_bool());
  EXPECT_EQ(Json("anna").as_string(), "anna");
  EXPECT_EQ(Json(JsonArray{1, 2}).as_array().at(1).as_int64(), 2);
  EXPECT_EQ(Json(JsonObject{{"a", 1}}).as_object().at("a").as_int64(), 1);
}

TEST(JsonTest, AnotherTypeThrowsWithoutTheValue) {
  const Json text("private");
  const auto names_only_the_types = [](const char* method, const char* wanted) {
    return ThrowsMessage<std::logic_error>(AllOf(HasSubstr(method), HasSubstr(wanted),
                                                 HasSubstr("a text"), Not(HasSubstr("private"))));
  };
  EXPECT_THAT([&] { static_cast<void>(text.as_bool()); },
              names_only_the_types("Json::as_bool", "true or false"));
  EXPECT_THAT([&] { static_cast<void>(text.as_int64()); },
              names_only_the_types("Json::as_int64", "a number"));
  EXPECT_THAT([&] { static_cast<void>(text.as_uint64()); },
              names_only_the_types("Json::as_uint64", "a number"));
  EXPECT_THAT([&] { static_cast<void>(text.as_double()); },
              names_only_the_types("Json::as_double", "a number"));
  EXPECT_THAT([&] { static_cast<void>(text.number_text()); },
              names_only_the_types("Json::number_text", "a number"));
  EXPECT_THAT([&] { static_cast<void>(text.as_array()); },
              names_only_the_types("Json::as_array", "a list"));
  EXPECT_THAT([&] { static_cast<void>(text.as_object()); },
              names_only_the_types("Json::as_object", "an object"));
  EXPECT_THROW(static_cast<void>(Json(1).as_string()), std::logic_error);
  EXPECT_THROW(static_cast<void>(Json(1).as_bool()), std::logic_error);
  EXPECT_THROW(static_cast<void>(Json().as_object()), std::logic_error);
}

TEST(JsonTest, AnIntegerFitsOrThrows) {
  const Json largest(std::numeric_limits<std::uint64_t>::max());
  EXPECT_EQ(largest.as_uint64(), std::numeric_limits<std::uint64_t>::max());
  EXPECT_THROW(static_cast<void>(largest.as_int64()), std::out_of_range);
  const Json smallest(std::numeric_limits<std::int64_t>::min());
  EXPECT_EQ(smallest.as_int64(), std::numeric_limits<std::int64_t>::min());
  EXPECT_THROW(static_cast<void>(smallest.as_uint64()), std::out_of_range);
  for (const char* number : {"1.0", "1e3", "0.5", "999999999999999999999999999999"}) {
    const Json value = Json::parse(number);
    EXPECT_THROW(static_cast<void>(value.as_int64()), std::out_of_range) << number;
    EXPECT_THROW(static_cast<void>(value.as_uint64()), std::out_of_range) << number;
  }
}

TEST(JsonTest, EachNumberHasADouble) {
  EXPECT_EQ(Json(3).as_double(), 3.0);
  EXPECT_EQ(Json(-1.5e-7).as_double(), -1.5e-7);
  EXPECT_EQ(Json::parse("999999999999999999999999999999").as_double(), 1e30);
  EXPECT_EQ(Json::parse("1.50").as_double(), 1.5);
  EXPECT_EQ(Json(std::numeric_limits<double>::max()).as_double(),
            std::numeric_limits<double>::max());
}

TEST(JsonTest, ComparesTheContent) {
  const JsonObject content{{"a", JsonArray{1, "b", nullptr, true}}};
  EXPECT_EQ(Json(content), Json(content));
  EXPECT_NE(Json(content), Json(JsonObject{{"a", JsonArray{1, "b", nullptr, false}}}));
  EXPECT_NE(Json(1), Json("1"));
  EXPECT_NE(Json(1), Json(true));
  EXPECT_NE(Json(), Json(false));
  EXPECT_NE(Json(JsonArray{}), Json(JsonObject{}));
}

TEST(JsonTest, NumbersAreEqualIfTheirDigitsAre) {
  EXPECT_EQ(Json(1), Json(std::uint8_t{1}));
  EXPECT_NE(Json(1), Json(1.0));
  EXPECT_NE(Json::parse("1.5"), Json::parse("1.50"));
}

TEST(JsonTest, CopiesShareTheirContent) {
  const Json value(JsonArray{1, 2, 3});
  const Json copy = value;  // NOLINT(performance-unnecessary-copy-initialization): the test
  EXPECT_EQ(&copy.as_array(), &value.as_array());
}

// Only the address sanitizer of the preset `dev` is sure to see a mistake here.
TEST(JsonTest, TakesAPartOfItself) {
  const std::string text =
      R"({"array":[1,[2]],"boolean":true,"null":null,"number":1.50,)"
      R"("object":{"a":{"b":1}},"string":"a text with more than 23 characters"})";
  const Json parts = Json::parse(text);
  for (const auto& [name, part] : parts.as_object()) {
    SCOPED_TRACE(name);
    Json object = Json::parse(text);
    object = object.as_object().at(name);
    EXPECT_EQ(object, part);
    Json list = Json::parse('[' + part.dump() + ']');
    list = list.as_array().at(0);
    EXPECT_EQ(list, part);
  }
}

TEST(JsonTest, AMovedValueLeavesNull) {
  static_assert(std::is_nothrow_move_constructible_v<Json> &&
                std::is_nothrow_move_assignable_v<Json>);
  Json source(JsonArray{1});
  Json target = std::move(source);
  EXPECT_TRUE(source.is_null());  // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
  EXPECT_EQ(target.dump(), "[1]");
  source = std::move(target);
  EXPECT_TRUE(target.is_null());  // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
  EXPECT_EQ(source.dump(), "[1]");
}

TEST(JsonTest, AMoveReplacesAValueOfAnyType) {
  const Json values =
      Json::parse(R"([null,true,1.50,"a text with more than 23 characters",[1],{"a":1}])");
  for (const Json& before : values.as_array()) {
    for (const Json& after : values.as_array()) {
      SCOPED_TRACE(before.dump() + " becomes " + after.dump());
      Json target = before;
      Json source = after;
      target = std::move(source);
      EXPECT_EQ(target, after);
      // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
      EXPECT_TRUE(source.is_null());
    }
  }
}

TEST(JsonTest, AMoveToItselfKeepsTheValue) {
  const Json values =
      Json::parse(R"([true,1.50,"a text with more than 23 characters",[1],{"a":1}])");
  for (const Json& before : values.as_array()) {
    Json value = before;
    // Compilers warn about a move to itself if they see it.
    Json& same = value;
    value = std::move(same);
    EXPECT_EQ(value, before);
  }
}

TEST(JsonTest, WhatIsWrittenCanBeRead) {
  const std::string text =
      R"({"a":[1,-2.50,1e3,999999999999999999999999999999,true,false,null,"b"],"c":{"d":{}}})";
  EXPECT_EQ(Json::parse(text).dump(), text);
}

TEST(JsonTest, ParseTakesSpacesAndSortsTheNames) {
  EXPECT_EQ(Json::parse(" {\"b\" : 1,\n\t\"a\": [ ] }\r\n").dump(), R"({"a":[],"b":1})");
}

TEST(JsonTest, ParseNamesTheProblemAndNotTheText) {
  const auto parsing = [](std::string_view text) {
    return [text] { static_cast<void>(Json::parse(text)); };
  };
  EXPECT_THAT(parsing(""), ThrowsMessage<std::invalid_argument>("Json::parse: the text is empty"));
  EXPECT_THAT(
      parsing(R"({"a": private})"),
      ThrowsMessage<std::invalid_argument>("Json::parse: the text is not valid JSON at byte 7"));
  EXPECT_THAT(parsing(R"({"private": 1, "private": 2})"),
              ThrowsMessage<std::invalid_argument>("Json::parse: a name is there twice"));
}

TEST(JsonTest, ParseTakes200Levels) {
  const auto nested = [](std::size_t levels) {
    return std::string(levels, '[') + std::string(levels, ']');
  };
  EXPECT_EQ(Json::parse(nested(200)).dump(), nested(200));
  EXPECT_THAT([&] { static_cast<void>(Json::parse(nested(201))); },
              ThrowsMessage<std::invalid_argument>("Json::parse: more than 200 levels"));
}

TEST(JsonTest, DumpEscapesWhatJsonAsksFor) {
  const std::string text("\"\\/\b\f\n\r\t\x01\x1f\x7f\0<\xC3\xA9\xE2\x80\xA8\xF0\x9F\x98\x80", 22);
  const std::string json = Json(text).dump();
  EXPECT_EQ(json,
            "\"\\\"\\\\/\\b\\f\\n\\r\\t\\u0001\\u001f\x7f\\u0000<\xC3\xA9\xE2\x80\xA8"
            "\xF0\x9F\x98\x80\"");
  EXPECT_EQ(Json::parse(json).as_string(), text);
}

TEST(JsonTest, DumpRefusesATextThatIsNotUtf8) {
  EXPECT_THAT([] { static_cast<void>(Json(JsonObject{{"a", "x\xFF"}}).dump()); },
              ThrowsMessage<std::invalid_argument>("Json::dump: a is not valid UTF-8"));
}

TEST(JsonTest, DumpWrites220Levels) {
  Json value(1);
  for (int level = 0; level < 220; ++level) value = JsonArray{value};
  EXPECT_EQ(value.dump(), std::string(220, '[') + "1" + std::string(220, ']'));
  EXPECT_THAT(
      [&] { static_cast<void>(Json(JsonArray{1, value}).dump()); },
      ThrowsMessage<std::invalid_argument>("Json::dump: [1] is too deep. At most 220 levels "
                                           "of lists and objects are possible"));
}

TEST(JsonTest, TheLocaleDoesNotChangeANumber) {
  const CommaLocale locale;
  ASSERT_TRUE(locale.is_set()) << "install the locale de_DE.UTF-8";
  EXPECT_EQ(Json(1.5).number_text(), "1.5");
  EXPECT_EQ(Json(1234567.5).dump(), "1234567.5");
  const Json read = Json::parse("[1.5,-2.25e3]");
  EXPECT_EQ(read.dump(), "[1.5,-2.25e3]");
  EXPECT_EQ(read.as_array().at(0).as_double(), 1.5);
  EXPECT_EQ(read.as_array().at(1).as_double(), -2250.0);
  EXPECT_THROW(static_cast<void>(Json::parse("1,5")), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(Json::parse("1e999")), std::invalid_argument);
}

}  // namespace
}  // namespace permit::test
