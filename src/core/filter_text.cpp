#include <cstddef>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

#include "core/call.h"
#include "json/number.h"

namespace permit::detail {
namespace {

bool reads_as(const std::string& text, double value) {
  try {
    return Json::parse(text).as_double() == value;
  } catch (const std::invalid_argument&) {
    // The largest numbers, rounded up, are outside of double.
    return false;
  }
}

/// Returns the shortest text with an exponent that gives the same double again, such as `-1.5e-07`.
/// The writer of Json does not always find the shortest one.
std::string shortest_text(double value) {
  constexpr int most_places = 16;
  std::ostringstream text;
  text.imbue(std::locale::classic());
  text << std::scientific;
  for (int places = 0; places <= most_places; ++places) {
    text.str("");
    text << std::setprecision(places) << value;
    if (reads_as(text.str(), value)) break;
  }
  return text.str();
}

/// Returns the shortest text of a double without an exponent. A whole number below 1e16 ends with
/// `.0`, and a larger one does not.
std::string plain_decimal(double value) {
  if (value == 0) return "0.0";
  const std::string shortest = shortest_text(value);
  const std::size_t mark = shortest.find('e');
  std::string_view number = std::string_view(shortest).substr(0, mark);
  std::string text;
  if (number.front() == '-') {
    text = "-";
    number.remove_prefix(1);
  }
  // The point is after the first digit.
  std::string digits(number.substr(0, 1));
  if (number.size() > 2) digits += number.substr(2);

  const bool is_small = shortest[mark + 1] == '-';
  const std::string_view exponent = std::string_view(shortest).substr(mark + 2);
  const auto places = to_integer<std::size_t>(exponent).value_or(0);
  if (is_small) return text.append("0.").append(places - 1, '0').append(digits);

  const std::size_t whole = places + 1;
  if (digits.size() > whole) return text.append(digits.insert(whole, 1, '.'));
  text.append(digits).append(whole - digits.size(), '0');
  return whole <= 16 ? text + ".0" : text;
}

}  // namespace

std::string filter_text(const Json& value) {
  switch (value.type()) {
    case Json::Type::boolean:
      return value.as_bool() ? "true" : "false";
    case Json::Type::number: {
      const std::string& digits = value.number_text();
      const bool is_integer = digits.find_first_of(".eE") == std::string::npos;
      return is_integer ? digits : plain_decimal(value.as_double());
    }
    case Json::Type::string:
      return value.as_string();
    case Json::Type::null:
    case Json::Type::array:
    case Json::Type::object:
      break;
  }
  throw std::logic_error("only a text, a number, true and false have a filter text");
}

}  // namespace permit::detail
