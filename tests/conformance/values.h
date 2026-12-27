// Turns the JSON of a wire case into arguments of the SDK, and results into JSON. It uses the
// reader of nlohmann and not permit::Json, so that a mistake of the SDK's reader cannot hide
// itself.
#ifndef PERMIT_TESTS_CONFORMANCE_VALUES_H
#define PERMIT_TESTS_CONFORMANCE_VALUES_H

#include <cstdint>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <permit/field.h>
#include <permit/json.h>
#include <permit/page.h>
#include <permit/proxy_config_secret.h>
#include <permit/secret.h>
#include <permit/timestamp.h>

namespace permit::test {

/// C++ cannot make this call. what() is the reason, such as `typed`.
class Unsupported : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// The dispatcher does not know an operation, a setting, an argument or a mark.
class UsageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// Throws Unsupported("typed") for a value that no argument of this type can be, or UsageError if
/// it has a mark that nobody knows. That includes `$secret`: who has the secrets puts the text in
/// its place before the call.
[[noreturn]] void refuse_type(const nlohmann::json& json);
/// Returns the object, or what `$data` has in it. Refuses everything else.
const nlohmann::json& members_of(const nlohmann::json& json);
const nlohmann::json& members_of(nlohmann::json&& json) = delete;
/// Returns the object, in the mark `$data` if it would look like a mark.
nlohmann::json as_data(nlohmann::json object);

/// Reads an argument. A value that the type cannot hold is Unsupported("typed").
template <class T>
struct Argument;
template <>
struct Argument<std::string> {
  static std::string read(const nlohmann::json& json);  // also $bytes
};
template <>
struct Argument<Secret> {
  static Secret read(const nlohmann::json& json) {
    return Secret(Argument<std::string>::read(json));
  }
};
template <>
struct Argument<ProxyConfigSecret> {
  /// A text has no mechanism, so a case with one also has `auth_mechanism`.
  static ProxyConfigSecret read(const nlohmann::json& json);
};
template <>
struct Argument<bool> {
  static bool read(const nlohmann::json& json);
};
template <>
struct Argument<std::int64_t> {
  static std::int64_t read(const nlohmann::json& json);  // also $int
};
template <>
struct Argument<Timestamp> {
  static Timestamp read(const nlohmann::json& json);
};
template <>
struct Argument<Json> {
  static Json read(const nlohmann::json& json);  // all marks, at any depth
};
template <>
struct Argument<JsonObject> {
  static JsonObject read(const nlohmann::json& json);
};
template <class T>
struct Argument<std::vector<T>> {
  static std::vector<T> read(const nlohmann::json& json) {
    if (!json.is_array()) refuse_type(json);
    std::vector<T> values;
    for (const nlohmann::json& item : json) values.push_back(Argument<T>::read(item));
    return values;
  }
};
template <class T>
struct Argument<std::map<std::string, T>> {
  static std::map<std::string, T> read(const nlohmann::json& json) {
    std::map<std::string, T> values;
    for (const auto& item : members_of(json).items()) {
      values.emplace(item.key(), Argument<T>::read(item.value()));
    }
    return values;
  }
};

/// Reads the fields of a request model, for the generated Argument of each. `json` has to live as
/// long as it.
class FieldsOf {
 public:
  explicit FieldsOf(const nlohmann::json& json, std::string_view model)
      : fields_(&members_of(json)), model_(model) {}

  /// Reads a constructor argument. A missing one or null is Unsupported("typed").
  template <class T>
  [[nodiscard]] T required(const char* name) {
    const nlohmann::json* value = take(name);
    if (value == nullptr || value->is_null()) throw Unsupported("typed");
    return Argument<T>::read(*value);
  }
  template <class T, bool Clearable>
  void field(const char* name, Field<T, Clearable>& out) {
    const nlohmann::json* value = take(name);
    if (value == nullptr) return;
    if (!value->is_null()) {
      out = Argument<T>::read(*value);
    } else if constexpr (Clearable) {
      out = nullptr;
    } else {
      throw Unsupported("typed");
    }
  }
  /// For a type that has no Field, such as User. A missing field leaves `out` as it is, and null is
  /// Unsupported("typed").
  template <class T>
  void plain(const char* name, T& out) {
    if (const nlohmann::json* value = take(name)) out = Argument<T>::read(*value);
  }
  template <class T>
  void plain(const char* name, std::optional<T>& out) {
    if (const nlohmann::json* value = take(name)) out = Argument<T>::read(*value);
  }
  /// Throws UsageError for a name that nobody read.
  void finish() const;

 private:
  /// Returns null for a field that is missing.
  [[nodiscard]] const nlohmann::json* take(const char* name);

  const nlohmann::json* fields_;
  std::string_view model_;
  std::set<std::string> read_{};
};

/// Writes a result with the names of the API. It is a class because an overloaded function that is
/// declared later would not be found for a list of models.
template <class T>
struct Returned;
template <>
struct Returned<std::string> {
  static nlohmann::json write(const std::string& value) { return value; }
};
template <>
struct Returned<Secret> {
  static nlohmann::json write(const Secret& value) { return {{"$secret_value", value.reveal()}}; }
};
template <>
struct Returned<ProxyConfigSecret> {
  static nlohmann::json write(const ProxyConfigSecret& value);
};
template <>
struct Returned<bool> {
  static nlohmann::json write(bool value) { return value; }
};
template <>
struct Returned<std::int64_t> {
  static nlohmann::json write(std::int64_t value);  // $int above 2^53 - 1
};
template <>
struct Returned<Timestamp> {
  static nlohmann::json write(Timestamp value);
};
template <>
struct Returned<Json> {
  static nlohmann::json write(const Json& value);  // $int, $float and $data where they are needed
};
template <>
struct Returned<JsonObject> {
  static nlohmann::json write(const JsonObject& value) { return Returned<Json>::write(value); }
};
template <class T>
struct Returned<std::vector<T>> {
  static nlohmann::json write(const std::vector<T>& values) {
    nlohmann::json items = nlohmann::json::array();
    for (const T& value : values) items.push_back(Returned<T>::write(value));
    return items;
  }
};
template <class T>
struct Returned<std::map<std::string, T>> {
  static nlohmann::json write(const std::map<std::string, T>& values) {
    nlohmann::json members = nlohmann::json::object();
    for (const auto& [name, value] : values) members[name] = Returned<T>::write(value);
    return as_data(std::move(members));
  }
};
template <class T>
struct Returned<Page<T>> {
  static nlohmann::json write(const Page<T>& page) {
    nlohmann::json json = {{"items", Returned<std::vector<T>>::write(page.items)}};
    if (page.total_count) json["total_count"] = *page.total_count;
    if (page.page_count) json["page_count"] = *page.page_count;
    return json;
  }
};

/// For the Returned of a model. A field that is not set stands for a null of the reply as well as
/// for a field that the reply lacks, and it is written as null.
template <class T>
void put(nlohmann::json& object, const char* name, const std::optional<T>& value) {
  object[name] = value ? Returned<T>::write(*value) : nlohmann::json();
}
template <class T, bool Clearable>
void put(nlohmann::json& object, const char* name, const Field<T, Clearable>& field) {
  put(object, name, field.value());
}
template <class T>
void put(nlohmann::json& object, const char* name, const T& value) {
  object[name] = Returned<T>::write(value);
}

template <class T, class = void>
struct HasPrint : std::false_type {};
template <class T>
struct HasPrint<T, std::void_t<decltype(std::declval<std::ostream&>() << std::declval<const T&>())>>
    : std::true_type {};

/// Returns what `<<` writes, one line for each item of a list. Empty for a type without `<<`.
template <class T>
std::string printed(const T& value) {
  if constexpr (HasPrint<T>::value) {
    std::ostringstream out;
    out << value;
    return out.str();
  } else {
    return {};
  }
}
template <class T>
std::string printed(const std::vector<T>& values) {
  std::string text;
  for (const T& value : values) text += printed(value) + '\n';
  return text;
}
template <class T>
std::string printed(const Page<T>& page) {
  return printed(page.items);
}

}  // namespace permit::test

#endif  // PERMIT_TESTS_CONFORMANCE_VALUES_H
