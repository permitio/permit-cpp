#include <permit/json.h>

#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <optional>

#include "json/body.h"
#include "json/codec.h"
#include "json/number.h"

static_assert(NLOHMANN_JSON_VERSION_MAJOR > 3 ||
                  (NLOHMANN_JSON_VERSION_MAJOR == 3 && NLOHMANN_JSON_VERSION_MINOR >= 12),
              "the SDK needs nlohmann/json 3.12.0 or later");

namespace permit {
namespace detail {

/// Builds a value from what the parser finds. It uses only texts of the SDK for a problem, because
/// those of the parser have a piece of what it read.
class JsonReader final : public nlohmann::json_sax<nlohmann::json> {
 public:
  /// `subject` is what the text is, such as "the body".
  JsonReader(std::string subject, std::size_t most_levels)
      : subject_(std::move(subject)), most_levels_(most_levels) {}

  /// Returns the value, or nothing if the text has a problem.
  std::optional<Json> read(std::string_view text) {
    if (text.empty()) {
      problem_ = subject_ + " is empty";
    } else if (text.find('\0') != std::string_view::npos) {
      // The parser takes it for the end of the text.
      problem_ = subject_ + " holds a NUL byte";
    } else if (text.substr(0, 3) == "\xEF\xBB\xBF") {
      problem_ = subject_ + " starts with a byte order mark";
    } else if (nlohmann::json::sax_parse(text.begin(), text.end(), this)) {
      return std::move(value_);
    }
    return std::nullopt;
  }
  [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

  bool null() override { return put(Json()); }
  bool boolean(bool value) override { return put(value); }
  bool number_integer(number_integer_t value) override { return put(value); }
  bool number_unsigned(number_unsigned_t value) override { return put(value); }
  /// Also for an integer of more than 64 bits.
  bool number_float(number_float_t /*value*/, const string_t& digits) override {
    Json value;
    value.value_ = Json::Number{digits};
    return put(std::move(value));
  }
  bool string(string_t& value) override { return put(std::move(value)); }
  bool binary(binary_t& /*value*/) override { return false; }

  bool start_object(std::size_t /*size*/) override { return open(true); }
  bool key(string_t& name) override {
    Level& level = levels_.back();
    if (level.members.find(name) != level.members.end()) {
      problem_ = "a name is there twice";
      return false;
    }
    level.name = std::move(name);
    return true;
  }
  bool end_object() override { return close(std::move(levels_.back().members)); }
  bool start_array(std::size_t /*size*/) override { return open(false); }
  bool end_array() override { return close(std::move(levels_.back().items)); }

  bool parse_error(std::size_t position, const std::string& /*token*/,
                   const nlohmann::json::exception& error) override {
    constexpr int number_out_of_range = 406;
    problem_ = error.id == number_out_of_range
                   ? "a number is outside of double"
                   : subject_ + " is not valid JSON at byte " + std::to_string(position);
    return false;
  }

 private:
  /// A list or an object that is still open.
  struct Level {
    bool is_object;
    JsonArray items{};
    JsonObject members{};
    /// The name of the next member.
    std::string name{};
  };

  bool open(bool is_object) {
    if (levels_.size() == most_levels_) {
      problem_ = "more than " + std::to_string(most_levels_) + " levels";
      return false;
    }
    levels_.push_back(Level{is_object});
    return true;
  }
  bool close(Json value) {
    levels_.pop_back();
    return put(std::move(value));
  }
  bool put(Json value) {
    if (levels_.empty()) {
      value_ = std::move(value);
    } else if (Level& level = levels_.back(); level.is_object) {
      level.members.emplace(std::move(level.name), std::move(value));
    } else {
      level.items.push_back(std::move(value));
    }
    return true;
  }

  std::string subject_;
  std::size_t most_levels_;
  std::vector<Level> levels_{};
  Json value_{};
  std::string problem_{};
};

Json read_body(std::string_view body) {
  // Some more than a caller can write, for the page and the model around a value.
  constexpr std::size_t most_levels = 220;
  JsonReader reader("the body", most_levels);
  std::optional<Json> value = reader.read(body);
  if (!value) throw InvalidReply(reader.problem());
  return *std::move(value);
}

}  // namespace detail

namespace {

const char* name_of(Json::Type type) {
  constexpr std::array<const char*, 6> names{"null",   "true or false", "a number",
                                             "a text", "a list",        "an object"};
  return names.at(static_cast<std::size_t>(type));
}

template <class Integer>
Integer integer_of(const Json& value, const char* method) {
  const std::optional<Integer> integer = detail::to_integer<Integer>(value.number_text());
  if (!integer) {
    throw std::out_of_range(std::string("Json::") + method +
                            ": the number has a fraction or an exponent, or does not fit");
  }
  return *integer;
}

}  // namespace

Json::Json(double value) {
  if (!std::isfinite(value)) {
    throw std::invalid_argument("a number is infinite or NaN, which JSON does not have");
  }
  value_ = Number{nlohmann::json(value).dump()};
}
Json::Json(JsonArray value) : value_(std::make_shared<const JsonArray>(std::move(value))) {}
Json::Json(JsonObject value) : value_(std::make_shared<const JsonObject>(std::move(value))) {}

Json Json::parse(std::string_view text) {
  constexpr std::size_t most_levels = 200;
  detail::JsonReader reader("the text", most_levels);
  std::optional<Json> value = reader.read(text);
  if (!value) throw std::invalid_argument("Json::parse: " + reader.problem());
  return *std::move(value);
}

template <class T>
const T& Json::get(Type wanted, const char* method) const {
  if (const T* value = std::get_if<T>(&value_)) return *value;
  throw std::logic_error(std::string("Json::") + method + ": the value is " + name_of(type()) +
                         " and not " + name_of(wanted));
}

bool Json::as_bool() const { return get<bool>(Type::boolean, "as_bool"); }
std::int64_t Json::as_int64() const {
  static_cast<void>(get<Number>(Type::number, "as_int64"));
  return integer_of<std::int64_t>(*this, "as_int64");
}
std::uint64_t Json::as_uint64() const {
  static_cast<void>(get<Number>(Type::number, "as_uint64"));
  return integer_of<std::uint64_t>(*this, "as_uint64");
}
double Json::as_double() const {
  return nlohmann::json::parse(get<Number>(Type::number, "as_double").text).get<double>();
}
const std::string& Json::as_string() const { return get<std::string>(Type::string, "as_string"); }
const JsonArray& Json::as_array() const {
  return *get<std::shared_ptr<const JsonArray>>(Type::array, "as_array");
}
const JsonObject& Json::as_object() const {
  return *get<std::shared_ptr<const JsonObject>>(Type::object, "as_object");
}
const std::string& Json::number_text() const {
  return get<Number>(Type::number, "number_text").text;
}

bool operator==(const Json& left, const Json& right) {
  if (left.type() != right.type()) return false;
  switch (left.type()) {
    case Json::Type::null:
      return true;
    case Json::Type::boolean:
      return left.as_bool() == right.as_bool();
    case Json::Type::number:
      return left.number_text() == right.number_text();
    case Json::Type::string:
      return left.as_string() == right.as_string();
    case Json::Type::array:
      return left.as_array() == right.as_array();
    case Json::Type::object:
      return left.as_object() == right.as_object();
  }
  return false;
}

}  // namespace permit
