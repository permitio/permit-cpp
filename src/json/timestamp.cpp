#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <optional>

#include "json/codec.h"
#include "json/print.h"

namespace permit::detail {
namespace {

using std::chrono::microseconds;

constexpr std::int64_t seconds_of_a_day = 86'400;
constexpr std::int64_t microseconds_of_a_second = 1'000'000;
constexpr std::int64_t microseconds_of_a_day = seconds_of_a_day * microseconds_of_a_second;

constexpr std::string_view all_digits = "0123456789";

struct Date {
  std::int64_t year;
  std::int64_t month;
  std::int64_t day;
};

// The calendar has the same form every 400 years. These two functions start each year in March, so
// that the leap day is its last one: http://howardhinnant.github.io/date_algorithms.html
constexpr std::int64_t days_of_an_era = 146'097;
constexpr std::int64_t era_to_1970 = 719'468;

constexpr std::int64_t divide_down(std::int64_t value, std::int64_t by) {
  return (value / by) - (value % by < 0 ? 1 : 0);
}

/// Returns the number of days from 1 March to the first day of a month, where March is 0.
constexpr std::int64_t days_before(std::int64_t month) { return ((153 * month) + 2) / 5; }
/// Returns the number of days before a year of an era.
constexpr std::int64_t days_of_years(std::int64_t years) {
  return (years * 365) + (years / 4) - (years / 100);
}

/// Returns the number of days since 1970-01-01.
constexpr std::int64_t days_of(const Date& date) {
  const std::int64_t year = date.month > 2 ? date.year : date.year - 1;
  const std::int64_t month = date.month > 2 ? date.month - 3 : date.month + 9;
  const std::int64_t era = divide_down(year, 400);
  return (era * days_of_an_era) + days_of_years(year - (era * 400)) + days_before(month) +
         date.day - 1 - era_to_1970;
}

Date date_of(std::int64_t days) {
  const std::int64_t shifted = days + era_to_1970;
  const std::int64_t era = divide_down(shifted, days_of_an_era);
  const std::int64_t day_of_era = shifted - (era * days_of_an_era);
  const std::int64_t year_of_era =
      (day_of_era - (day_of_era / 1'460) + (day_of_era / 36'524) - (day_of_era / 146'096)) / 365;
  const std::int64_t day_of_year = day_of_era - days_of_years(year_of_era);
  const std::int64_t month = ((5 * day_of_year) + 2) / 153;
  const std::int64_t year = (era * 400) + year_of_era;
  const std::int64_t day = day_of_year - days_before(month) + 1;
  return month < 10 ? Date{year, month + 3, day} : Date{year + 1, month - 9, day};
}

std::int64_t days_in(std::int64_t year, std::int64_t month) {
  const Date next = month == 12 ? Date{year + 1, 1, 1} : Date{year, month + 1, 1};
  return days_of(next) - days_of({year, month, 1});
}

/// Takes the parts of a text from its start. After the first part that is not there, nothing more
/// counts, and is_done() is false.
class Parts {
 public:
  explicit Parts(std::string_view text) : rest_(text) {}

  /// Takes this many digits, for a number between `least` and `most`.
  std::int64_t number(std::size_t digits, std::int64_t least, std::int64_t most) {
    std::int64_t value = 0;
    for (std::size_t i = 0; i < digits; ++i) value = (value * 10) + digit();
    if (value < least || value > most) is_valid_ = false;
    return value;
  }
  /// Takes one of these characters and returns it.
  char one_of(std::string_view characters) {
    if (!next_is(characters)) {
      is_valid_ = false;
      return '\0';
    }
    const char character = rest_.front();
    rest_.remove_prefix(1);
    return character;
  }
  [[nodiscard]] bool next_is(std::string_view characters) const {
    return !rest_.empty() && characters.find(rest_.front()) != std::string_view::npos;
  }
  [[nodiscard]] bool is_done() const { return is_valid_ && rest_.empty(); }

 private:
  std::int64_t digit() { return next_is(all_digits) ? one_of(all_digits) - '0' : fail(); }
  std::int64_t fail() {
    is_valid_ = false;
    return 0;
  }

  std::string_view rest_;
  bool is_valid_ = true;
};

/// Reads a time such as `2026-01-02T03:04:05.123456+00:00`. Without a zone it is in UTC.
std::optional<Timestamp> parse(std::string_view text) {
  Parts parts(text);
  Date date{};
  date.year = parts.number(4, 0, 9'999);
  parts.one_of("-");
  date.month = parts.number(2, 1, 12);
  parts.one_of("-");
  date.day = parts.number(2, 1, 31);
  parts.one_of("Tt");
  std::int64_t seconds = parts.number(2, 0, 23) * 3'600;
  parts.one_of(":");
  seconds += parts.number(2, 0, 59) * 60;
  parts.one_of(":");
  seconds += parts.number(2, 0, 59);

  std::int64_t fraction = 0;
  if (parts.next_is(".")) {
    parts.one_of(".");
    std::int64_t unit = microseconds_of_a_second / 10;
    fraction = parts.number(1, 0, 9) * unit;
    while (parts.next_is(all_digits)) {
      unit /= 10;
      fraction += parts.number(1, 0, 9) * unit;
    }
  }

  if (parts.next_is("Zz")) {
    parts.one_of("Zz");
  } else if (parts.next_is("+-")) {
    const std::int64_t sign = parts.one_of("+-") == '+' ? 1 : -1;
    const std::int64_t hours = parts.number(2, 0, 23);
    parts.one_of(":");
    seconds -= sign * ((hours * 3'600) + (parts.number(2, 0, 59) * 60));
  }

  if (!parts.is_done() || date.day > days_in(date.year, date.month)) return std::nullopt;
  seconds += days_of(date) * seconds_of_a_day;
  return Timestamp(microseconds((seconds * microseconds_of_a_second) + fraction));
}

void add_padded(std::string& out, std::int64_t value, std::size_t width) {
  const std::string digits = std::to_string(value < 0 ? -value : value);
  if (value < 0) out += '-';
  out.append(width - std::min(width, digits.size()), '0').append(digits);
}

}  // namespace

Timestamp Codec<Timestamp>::read(const Json& json, const Where& where) {
  const std::optional<Timestamp> time =
      json.type() == Json::Type::string ? parse(json.as_string()) : std::nullopt;
  if (!time) refuse(where, "must be a date and time");
  return *time;
}

Json Codec<Timestamp>::write(Timestamp value) {
  constexpr Timestamp first(microseconds(days_of({0, 1, 1}) * microseconds_of_a_day));
  constexpr Timestamp end(microseconds(days_of({10'000, 1, 1}) * microseconds_of_a_day));
  if (value < first || value >= end) {
    throw std::invalid_argument("a time is outside of the years 0 to 9999");
  }
  std::string text;
  print(text, value);
  return text;
}

void print(std::string& out, Timestamp value) {
  const std::int64_t since_1970 = value.time_since_epoch().count();
  const std::int64_t days = divide_down(since_1970, microseconds_of_a_day);
  // Without a multiplication of the days, which could be too large for the first ones.
  std::int64_t rest = since_1970 % microseconds_of_a_day;
  if (rest < 0) rest += microseconds_of_a_day;
  const std::int64_t fraction = rest % microseconds_of_a_second;
  const std::int64_t seconds = rest / microseconds_of_a_second;

  const Date date = date_of(days);
  add_padded(out, date.year, 4);
  out += '-';
  add_padded(out, date.month, 2);
  out += '-';
  add_padded(out, date.day, 2);
  out += 'T';
  add_padded(out, seconds / 3'600, 2);
  out += ':';
  add_padded(out, seconds / 60 % 60, 2);
  out += ':';
  add_padded(out, seconds % 60, 2);
  if (fraction != 0) {
    out += '.';
    add_padded(out, fraction, 6);
  }
  out += 'Z';
}

}  // namespace permit::detail
