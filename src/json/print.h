#ifndef PERMIT_JSON_PRINT_H
#define PERMIT_JSON_PRINT_H

#include <cstdint>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <permit/field.h>
#include <permit/json.h>
#include <permit/secret.h>
#include <permit/timestamp.h>

namespace permit::detail {

inline constexpr std::string_view redacted = "[REDACTED]";

void print(std::string& out, const std::string& value);
void print(std::string& out, const Secret& value);
void print(std::string& out, bool value);
void print(std::string& out, std::int64_t value);
void print(std::string& out, Timestamp value);
void print(std::string& out, const Json& value);

template <class T>
inline constexpr bool is_basic =
    std::is_same_v<T, std::string> || std::is_same_v<T, Secret> || std::is_same_v<T, bool> ||
    std::is_same_v<T, std::int64_t> || std::is_same_v<T, Timestamp> || std::is_same_v<T, Json>;
template <class T>
inline constexpr bool is_list = false;
template <class T>
inline constexpr bool is_list<std::vector<T>> = true;
template <class T>
inline constexpr bool is_map = false;
template <class T, class Compare>
inline constexpr bool is_map<std::map<std::string, T, Compare>> = true;

/// Adds a value: `[a, b]` for a list, `{name=value}` for a map, and what `<<` writes for a model or
/// an enum.
template <class T>
void print_any(std::string& out, const T& value) {
  if constexpr (is_basic<T>) {
    print(out, value);
  } else if constexpr (is_list<T>) {
    out += '[';
    std::string_view separator;
    for (const auto& item : value) {
      out += separator;
      print_any(out, item);
      separator = ", ";
    }
    out += ']';
  } else if constexpr (is_map<T>) {
    out += '{';
    std::string_view separator;
    for (const auto& [name, member] : value) {
      out += separator;
      print(out, name);
      out += '=';
      print_any(out, member);
      separator = ", ";
    }
    out += '}';
  } else {
    std::ostringstream text;
    text << value;
    out += text.str();
  }
}

/// Builds the line that `<<` writes for a model, such as `UserCreate{key=anna, email=[REDACTED]}`.
/// A field that is not set is left out.
class ModelText {
 public:
  explicit ModelText(std::string_view model) : text_(model) { text_ += '{'; }

  template <class T>
  ModelText& add(std::string_view name, const T& value) {
    start(name);
    print_any(text_, value);
    return *this;
  }
  template <class T>
  ModelText& add(std::string_view name, const std::optional<T>& value) {
    return value ? add(name, *value) : *this;
  }
  template <class T, bool Clearable>
  ModelText& add(std::string_view name, const Field<T, Clearable>& field) {
    return field.is_null() ? add_null(name) : add(name, field.value());
  }

  /// Adds a field that can hold a credential or personal data, without its value.
  template <class T>
  ModelText& hide(std::string_view name, const T&) {
    start(name);
    text_ += redacted;
    return *this;
  }
  template <class T>
  ModelText& hide(std::string_view name, const std::optional<T>& value) {
    return value ? hide(name, *value) : *this;
  }
  template <class T, bool Clearable>
  ModelText& hide(std::string_view name, const Field<T, Clearable>& field) {
    return field.is_null() ? add_null(name) : hide(name, field.value());
  }

  /// Returns the line. Call it once, at the end.
  [[nodiscard]] std::string finish();

 private:
  void start(std::string_view name);
  ModelText& add_null(std::string_view name);

  std::string text_;
  bool has_fields_ = false;
};

}  // namespace permit::detail

#endif  // PERMIT_JSON_PRINT_H
