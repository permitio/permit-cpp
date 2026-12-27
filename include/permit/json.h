#ifndef PERMIT_JSON_H
#define PERMIT_JSON_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace permit {

class Json;
/// A JSON list.
using JsonArray = std::vector<Json>;
/// A JSON object. Its names are sorted.
///
/// To replace a JsonObject or a JsonArray by a part of itself, copy the part first, as in
/// `object = permit::JsonObject(object.at("address").as_object())`. A Json does this by itself.
using JsonObject = std::map<std::string, Json, std::less<>>;

namespace detail {
class JsonReader;

/// Returns the text. Throws std::invalid_argument for a null pointer.
inline std::string text_of(const char* text) {
  if (text == nullptr) throw std::invalid_argument("a text is a null pointer");
  return text;
}
}  // namespace detail

/// A JSON value, for attributes, contexts and settings.
///
///     permit::User user = "john@example.com";
///     user.attributes = {{"level", 3}, {"tags", permit::JsonArray{"a", "b"}},
///                        {"address", permit::JsonObject{{"city", "Oslo"}}}};
///
/// A list and an object inside another one need their type name: braces alone do not compile,
/// because `{"a"}` could be a list or a text. A list that is the only item of a list needs a Json
/// around it, as in `JsonArray{Json(JsonArray{1, 2})}`: without it, some compilers, such as Clang
/// before version 20, make the list `[1,2]` and not `[[1,2]]`.
///
/// A value does not change after it was made, and copies share their content. A number keeps its
/// digits, so a large integer from the API stays exact.
class Json {
  template <class N>
  static constexpr bool is_integer =
      std::is_integral_v<N> && !std::is_same_v<N, bool> && !std::is_same_v<N, char> &&
      !std::is_same_v<N, wchar_t> && !std::is_same_v<N, char16_t> && !std::is_same_v<N, char32_t>;

 public:
  /// What a value is, in the words of JSON.
  enum class Type {
    /// No value. is_null() is true.
    null,
    /// True or false, for as_bool().
    boolean,
    /// An integer or a decimal, for as_int64(), as_uint64(), as_double() and number_text().
    number,
    /// A text, for as_string().
    string,
    /// A list of values, for as_array().
    array,
    /// Values by their names, for as_object().
    object
  };

  /// Creates null.
  explicit Json() noexcept = default;
  /// Creates null.
  Json(std::nullptr_t) noexcept {}
  /// Creates true or false. It takes only a bool, and nothing that converts to one.
  template <class B, std::enable_if_t<std::is_same_v<B, bool>, int> = 0>
  Json(B value) noexcept : value_(value) {}
  /// Creates a number of any integer type.
  template <class N, std::enable_if_t<is_integer<N>, char> = 0>
  Json(N value) : value_(Number{std::to_string(value)}) {}
  /// Creates a number. Throws std::invalid_argument for a value that is not finite.
  Json(double value);
  /// Creates a text. Throws std::invalid_argument for a null pointer.
  Json(const char* value) : value_(detail::text_of(value)) {}
  /// Creates a text.
  Json(std::string_view value) : value_(std::string(value)) {}
  /// Creates a text.
  Json(std::string value) : value_(std::move(value)) {}
  /// Creates a list.
  Json(JsonArray value);
  /// Creates an object.
  Json(JsonObject value);

  /// A single character does not compile, because it could be a text or a number.
  Json(char) = delete;
  /// Does not compile either.
  Json(wchar_t) = delete;
  /// Does not compile either.
  Json(char16_t) = delete;
  /// Does not compile either.
  Json(char32_t) = delete;
#ifdef __cpp_char8_t
  /// Does not compile either.
  Json(char8_t) = delete;
#endif
  /// Does not compile. Write JsonArray{...} or JsonObject{...}.
  Json(std::initializer_list<Json>) = delete;

  /// Shares the content of a list or an object.
  Json(const Json&) = default;
  /// Shares the content of a list or an object. `other` can be a part of this value.
  Json& operator=(const Json& other) { return *this = Json(other); }
  /// Leaves null in `other`.
  Json(Json&& other) noexcept {
    // Not std::exchange: GCC 12 and later wrongly warn that its result is not initialized.
    value_.swap(other.value_);
  }
  /// Leaves null in `other`.
  Json& operator=(Json&& other) noexcept {
    Json taken(std::move(other));
    value_.swap(taken.value_);
    return *this;
  }
  /// Lets go of the content.
  ~Json() = default;

  /// Reads a JSON text. Throws std::invalid_argument for a text that is not valid JSON, that has a
  /// name twice in one object, a number outside of double or more than 200 levels.
  [[nodiscard]] static Json parse(std::string_view text);
  /// Returns the value as a JSON text in one line. Throws std::invalid_argument for a text that is
  /// not valid UTF-8, and for more levels than a reply of the API can have.
  [[nodiscard]] std::string dump() const;

  /// Returns what the value is.
  [[nodiscard]] Type type() const noexcept { return static_cast<Type>(value_.index()); }
  /// Returns whether the value is null.
  [[nodiscard]] bool is_null() const noexcept { return type() == Type::null; }

  /// Returns true or false. Throws std::logic_error if the value is something else.
  [[nodiscard]] bool as_bool() const;
  /// Returns an integer. Throws std::logic_error if the value is no number, and std::out_of_range
  /// if it does not fit or has a fraction or an exponent.
  [[nodiscard]] std::int64_t as_int64() const;
  /// Returns an integer. Throws as as_int64 does.
  [[nodiscard]] std::uint64_t as_uint64() const;
  /// Returns the double that is nearest to the number. Throws std::logic_error if the value is no
  /// number.
  [[nodiscard]] double as_double() const;
  /// Returns a text. Throws std::logic_error if the value is something else.
  [[nodiscard]] const std::string& as_string() const;
  /// Returns a list. Throws std::logic_error if the value is something else.
  [[nodiscard]] const JsonArray& as_array() const;
  /// Returns an object. Throws std::logic_error if the value is something else.
  [[nodiscard]] const JsonObject& as_object() const;
  /// Returns the digits of a number as they were sent or read. Throws std::logic_error if the value
  /// is no number.
  [[nodiscard]] const std::string& number_text() const;

  /// Compares the content. Numbers are equal if they have the same digits, so 1 is not 1.0.
  friend bool operator==(const Json& left, const Json& right);
  friend bool operator!=(const Json& left, const Json& right) { return !(left == right); }

 private:
  struct Number {
    std::string text;
  };
  // In the order of Type.
  std::variant<std::monostate, bool, Number, std::string, std::shared_ptr<const JsonArray>,
               std::shared_ptr<const JsonObject>>
      value_;

  friend class detail::JsonReader;
  template <class T>
  [[nodiscard]] const T& get(Type wanted, const char* method) const;
};

}  // namespace permit

#endif  // PERMIT_JSON_H
