#include <gtest/gtest.h>
#include <ostream>
#include <stdexcept>
#include <string>

#include "core/call.h"

namespace permit::test {
namespace {

using detail::filter_text;

struct Filter {
  std::string name;
  std::string json;
  std::string text;
};
std::ostream& operator<<(std::ostream& out, const Filter& filter) { return out << filter.name; }

class FilterTextTest : public testing::TestWithParam<Filter> {};

TEST_P(FilterTextTest, IsAsTheApiStoresTheValue) {
  EXPECT_EQ(filter_text(Json::parse(GetParam().json)), GetParam().text);
}

INSTANTIATE_TEST_SUITE_P(
    Values, FilterTextTest,
    testing::Values(Filter{"True", "true", "true"}, Filter{"False", "false", "false"},
                    Filter{"Text", R"("a b")", "a b"}, Filter{"EmptyText", R"("")", ""},
                    Filter{"Integer", "42", "42"}, Filter{"NegativeInteger", "-42", "-42"},
                    Filter{"LargeInteger", "18446744073709551615", "18446744073709551615"},
                    Filter{"IntegerOver64Bits", "1000000000000000000000001",
                           "1000000000000000000000001"},
                    Filter{"Fraction", "0.5", "0.5"}, Filter{"NegativeFraction", "-1.25", "-1.25"},
                    Filter{"Whole", "10.0", "10.0"}, Filter{"WholeWithMoreZeros", "10.000", "10.0"},
                    Filter{"Zero", "0.0", "0.0"}, Filter{"NegativeZero", "-0.0", "0.0"},
                    Filter{"Exponent", "1e7", "10000000.0"},
                    Filter{"NegativeWithExponent", "-1E7", "-10000000.0"},
                    Filter{"MoreDigitsThanADouble", "0.1000000000000000055511151231257827", "0.1"}),
    [](const auto& test) { return test.param.name; });

INSTANTIATE_TEST_SUITE_P(
    LargeAndSmall, FilterTextTest,
    testing::Values(
        Filter{"FifteenZeros", "1e15", "1000000000000000.0"},
        Filter{"NegativeFifteenZeros", "-1e15", "-1000000000000000.0"},
        Filter{"FractionOfASixteenDigitNumber", "1234567890123456.8", "1234567890123456.8"},
        Filter{"LargestBelowTheLimit", "9999999999999998.0", "9999999999999998.0"},
        Filter{"SixteenZeros", "1e16", "10000000000000000"},
        Filter{"SeventeenDigits", "1.2345678901234568e16", "12345678901234568"},
        Filter{"FifteenHalf", "1.5e16", "15000000000000000"},
        Filter{"TwentyThreeZeros", "2e23", "200000000000000000000000"},
        Filter{"Largest", "1.7976931348623157e308", "17976931348623157" + std::string(292, '0')},
        Filter{"FourPlaces", "0.0001", "0.0001"}, Filter{"FivePlaces", "0.00001", "0.00001"},
        Filter{"SmallNegative", "-1.5e-07", "-0.00000015"},
        Filter{"Smallest", "5e-324", "0." + std::string(323, '0') + "5"}),
    [](const auto& test) { return test.param.name; });

TEST(FilterTextTest, ShortDecimalsStayAsTheyAreWritten) {
  for (int number = 1; number < 5'000; ++number) {
    const std::string digits = std::to_string(number);
    const std::string padded = std::string(5 - digits.size(), '0') + digits;
    std::string text = padded.substr(0, 2) + '.' + padded.substr(2);
    if (text.front() == '0') text.erase(0, 1);
    while (text.back() == '0' && text[text.size() - 2] != '.') text.pop_back();
    ASSERT_EQ(filter_text(Json::parse(text)), text);
  }
}

TEST(FilterTextTest, RefusesAValueOfManyParts) {
  EXPECT_THROW(static_cast<void>(filter_text(Json())), std::logic_error);
  EXPECT_THROW(static_cast<void>(filter_text(Json(JsonArray{}))), std::logic_error);
  EXPECT_THROW(static_cast<void>(filter_text(Json(JsonObject{}))), std::logic_error);
}

}  // namespace
}  // namespace permit::test
