#include "conformance/values.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>

namespace permit::test {
namespace {

using Microseconds = std::chrono::microseconds;

/// The largest whole number that every reader of JSON keeps.
constexpr std::int64_t largest_plain = 9'007'199'254'740'991;

/// An object with a single name that starts with `$`. `name` is empty for everything else.
struct Mark {
  std::string name{};
  const nlohmann::json* content = nullptr;
};

Mark mark_of(const nlohmann::json& json) {
  if (!json.is_object() || json.size() != 1) return {};
  const auto member = json.begin();
  if (member.key().rfind('$', 0) != 0) return {};
  const std::string& name = member.key();
  if (name == "$secret") throw UsageError("$secret needs its text in its place before the call");
  if (name == "$data") {
    if (!member->is_object()) throw UsageError("$data needs an object");
  } else if (name == "$int" || name == "$float" || name == "$bytes") {
    if (!member->is_string()) throw UsageError(name + " needs a text");
  } else {
    throw UsageError("there is no mark " + name);
  }
  return {name, &*member};
}

/// Reads the text of `$int`. More than 64 bits are a fraction for the reader of nlohmann.
nlohmann::json whole(const std::string& text) {
  if (text.find_first_not_of("-0123456789") == std::string::npos) {
    nlohmann::json number = nlohmann::json::parse(text, nullptr, false);
    if (number.is_number()) return number;
  }
  throw UsageError("$int needs digits, and not " + text);
}

double fraction(const std::string& text) {
  if (text == "nan") return std::numeric_limits<double>::quiet_NaN();
  if (text == "inf") return std::numeric_limits<double>::infinity();
  if (text == "-inf") return -std::numeric_limits<double>::infinity();
  const nlohmann::json number = nlohmann::json::parse(text, nullptr, false);
  if (!number.is_number()) throw UsageError("$float needs a number, and not " + text);
  return number.get<double>();
}

std::string decoded(const std::string& base64) {
  constexpr std::string_view digits =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string bytes;
  std::uint32_t bits = 0;
  int count = 0;
  for (const char digit : base64.substr(0, base64.find('='))) {
    const std::size_t value = digits.find(digit);
    if (value == std::string_view::npos) throw UsageError("$bytes needs Base64, not " + base64);
    bits = (bits << 6U | static_cast<std::uint32_t>(value)) & 0xFFFFU;
    count += 6;
    if (count < 8) continue;
    count -= 8;
    bytes += static_cast<char>(bits >> static_cast<unsigned>(count) & 0xFFU);
  }
  return bytes;
}

// Times. The calendar is not the one of the SDK, so that a mistake there shows.

bool is_leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

int days_in(int year, int month) {
  constexpr std::array<int, 12> days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return month == 2 && is_leap(year) ? 29 : days.at(static_cast<std::size_t>(month - 1));
}

/// Reads `length` digits at `start` as a number. Throws Unsupported if they are no digits.
int digits_at(const std::string& text, std::size_t start, std::size_t length) {
  int number = 0;
  for (std::size_t i = start; i < start + length; ++i) {
    if (i >= text.size() || text[i] < '0' || text[i] > '9') throw Unsupported("typed");
    number = (number * 10) + (text[i] - '0');
  }
  return number;
}

int digits_in(const std::string& text, std::size_t start, int low, int high) {
  const int number = digits_at(text, start, 2);
  if (number < low || number > high) throw Unsupported("typed");
  return number;
}

/// Reads `Z`, `+02:00` or nothing at the end of a time.
std::chrono::minutes zone_at(const std::string& text, std::size_t start) {
  if (start == text.size() || text.substr(start) == "Z") return std::chrono::minutes(0);
  const bool has_form = text.size() == start + 6 && text[start + 3] == ':' &&
                        (text[start] == '+' || text[start] == '-');
  if (!has_form) throw Unsupported("typed");
  const std::chrono::minutes ahead = std::chrono::hours(digits_in(text, start + 1, 0, 23)) +
                                     std::chrono::minutes(digits_in(text, start + 4, 0, 59));
  return text[start] == '+' ? ahead : -ahead;
}

/// Reads a time such as `2026-01-02T03:04:05.123456Z`. Without a zone it is in UTC.
Timestamp read_time(const std::string& text) {
  constexpr std::string_view form = "0000-00-00T00:00:00";
  for (std::size_t i = 0; i < form.size(); ++i) {
    if (form[i] != '0' && (i >= text.size() || text[i] != form[i])) throw Unsupported("typed");
  }
  const int year = digits_at(text, 0, 4);
  const int month = digits_in(text, 5, 1, 12);
  int days = digits_in(text, 8, 1, days_in(year, month)) - 1;
  for (int each = 1; each < month; ++each) days += days_in(year, each);
  for (int each = 1970; each < year; ++each) days += is_leap(each) ? 366 : 365;
  for (int each = year; each < 1970; ++each) days -= is_leap(each) ? 366 : 365;

  std::size_t end = form.size();
  int micros = 0;
  if (end < text.size() && text[end] == '.') {
    const std::size_t start = ++end;
    while (end < text.size() && text[end] >= '0' && text[end] <= '9') ++end;
    // A Timestamp has six digits.
    if (end == start || end - start > 6) throw Unsupported("typed");
    micros = digits_at(text.substr(start, end - start).append(6 - (end - start), '0'), 0, 6);
  }
  return Timestamp(std::chrono::hours(24) * days + std::chrono::hours(digits_in(text, 11, 0, 23)) +
                   std::chrono::minutes(digits_in(text, 14, 0, 59)) +
                   std::chrono::seconds(digits_in(text, 17, 0, 59)) + Microseconds(micros) -
                   zone_at(text, end));
}

std::string write_time(Timestamp time) {
  constexpr std::int64_t second = 1'000'000;
  constexpr std::int64_t day = 86'400 * second;
  std::int64_t rest = time.time_since_epoch().count();
  int year = 1970;
  int month = 1;
  while (rest < 0) rest += day * (is_leap(--year) ? 366 : 365);
  while (rest >= day * (is_leap(year) ? 366 : 365)) rest -= day * (is_leap(year++) ? 366 : 365);
  while (rest >= day * days_in(year, month)) rest -= day * days_in(year, month++);

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::setfill('0') << std::setw(4) << year << '-' << std::setw(2) << month << '-'
      << std::setw(2) << (rest / day) + 1 << 'T' << std::setw(2) << rest / (3600 * second) % 24
      << ':' << std::setw(2) << rest / (60 * second) % 60 << ':' << std::setw(2)
      << rest / second % 60 << '.' << std::setw(6) << rest % second << 'Z';
  return out.str();
}

/// Writes a number of a reply without the loss of a digit.
nlohmann::json number_of(const std::string& text) {
  if (text.find_first_of(".eE") == std::string::npos) {
    // Texts of the same length compare as their numbers.
    const std::string digits = text.front() == '-' ? text.substr(1) : text;
    const std::string largest = std::to_string(largest_plain);
    const bool is_plain =
        digits.size() < largest.size() || (digits.size() == largest.size() && digits <= largest);
    if (is_plain) return nlohmann::json::parse(text);
    return {{"$int", text}};
  }
  nlohmann::json number = nlohmann::json::parse(text);
  const double value = number.get<double>();
  if (number.dump() == text && value != std::floor(value)) return number;
  return {{"$float", text}};
}

}  // namespace

void refuse_type(const nlohmann::json& json) {
  static_cast<void>(mark_of(json));
  throw Unsupported("typed");
}

const nlohmann::json& members_of(const nlohmann::json& json) {
  const Mark mark = mark_of(json);
  if (mark.name == "$data") return *mark.content;
  if (!json.is_object() || !mark.name.empty()) refuse_type(json);
  return json;
}

nlohmann::json as_data(nlohmann::json object) {
  if (object.size() != 1 || object.begin().key().rfind('$', 0) != 0) return object;
  return {{"$data", std::move(object)}};
}

std::string Argument<std::string>::read(const nlohmann::json& json) {
  if (json.is_string()) return json.get<std::string>();
  const Mark mark = mark_of(json);
  if (mark.name != "$bytes") refuse_type(json);
  return decoded(mark.content->get<std::string>());
}

ProxyConfigSecret Argument<ProxyConfigSecret>::read(const nlohmann::json& json) {
  if (json.is_string()) return ProxyConfigSecret::stored(json.get<std::string>());
  return ProxyConfigSecret::headers(Argument<std::map<std::string, std::string>>::read(json));
}

bool Argument<bool>::read(const nlohmann::json& json) {
  if (!json.is_boolean()) refuse_type(json);
  return json.get<bool>();
}

std::int64_t Argument<std::int64_t>::read(const nlohmann::json& json) {
  const Mark mark = mark_of(json);
  const nlohmann::json number =
      mark.name == "$int" ? whole(mark.content->get<std::string>()) : json;
  constexpr std::uint64_t most = std::numeric_limits<std::int64_t>::max();
  if (!number.is_number_integer()) refuse_type(json);
  if (number.is_number_unsigned() && number.get<std::uint64_t>() > most) refuse_type(json);
  return number.get<std::int64_t>();
}

Timestamp Argument<Timestamp>::read(const nlohmann::json& json) {
  return read_time(Argument<std::string>::read(json));
}

Json Argument<Json>::read(const nlohmann::json& json) {
  const Mark mark = mark_of(json);
  if (mark.name == "$bytes") return decoded(mark.content->get<std::string>());
  if (mark.name == "$float") return fraction(mark.content->get<std::string>());
  if (mark.name == "$int") {
    const auto text = mark.content->get<std::string>();
    const nlohmann::json number = whole(text);
    return number.is_number_integer() ? read(number) : Json::parse(text);
  }
  if (json.is_null()) return nullptr;
  if (json.is_boolean()) return json.get<bool>();
  if (json.is_string()) return json.get<std::string>();
  if (json.is_number_unsigned()) return json.get<std::uint64_t>();
  if (json.is_number_integer()) return json.get<std::int64_t>();
  if (json.is_number()) return json.get<double>();
  if (json.is_array()) return Argument<JsonArray>::read(json);
  return Argument<JsonObject>::read(json);
}

JsonObject Argument<JsonObject>::read(const nlohmann::json& json) {
  JsonObject members;
  for (const auto& item : members_of(json).items()) {
    members.emplace(item.key(), Argument<Json>::read(item.value()));
  }
  return members;
}

const nlohmann::json* FieldsOf::take(const char* name) {
  read_.emplace(name);
  const auto field = fields_->find(name);
  return field == fields_->end() ? nullptr : &*field;
}

void FieldsOf::finish() const {
  for (const auto& field : fields_->items()) {
    if (read_.count(field.key()) == 0) {
      throw UsageError(std::string(model_).append(" has no field ").append(field.key()));
    }
  }
}

nlohmann::json Returned<ProxyConfigSecret>::write(const ProxyConfigSecret& value) {
  if (value.text()) return Returned<Secret>::write(*value.text());
  using Headers = std::map<std::string, Secret>;
  return Returned<Headers>::write(value.header_values().value_or(Headers{}));
}

nlohmann::json Returned<std::int64_t>::write(std::int64_t value) {
  if (value >= -largest_plain && value <= largest_plain) return value;
  return {{"$int", std::to_string(value)}};
}

nlohmann::json Returned<Timestamp>::write(Timestamp value) { return write_time(value); }

nlohmann::json Returned<Json>::write(const Json& value) {
  switch (value.type()) {
    case Json::Type::null:
      return nullptr;
    case Json::Type::boolean:
      return value.as_bool();
    case Json::Type::number:
      return number_of(value.number_text());
    case Json::Type::string:
      return value.as_string();
    case Json::Type::array:
      return Returned<JsonArray>::write(value.as_array());
    case Json::Type::object:
      break;
  }
  nlohmann::json members = nlohmann::json::object();
  for (const auto& [name, member] : value.as_object()) members[name] = write(member);
  return as_data(std::move(members));
}

}  // namespace permit::test
