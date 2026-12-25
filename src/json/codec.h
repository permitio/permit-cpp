#ifndef PERMIT_JSON_CODEC_H
#define PERMIT_JSON_CODEC_H

#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/field.h>
#include <permit/json.h>
#include <permit/secret.h>
#include <permit/timestamp.h>

#include "json/text.h"

namespace permit::detail {

/// A reply that is not what the operation returns. The Caller makes the public error of it. what()
/// is a text such as "UserRead.key is missing", and never has a piece of the reply.
class InvalidReply : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

/// Where a value is in a reply, for the text of an error: a field of a model, or "the reply"
/// without a field.
struct Where {
  std::string_view model;
  std::string_view field;
};
/// Throws InvalidReply.
[[noreturn]] void refuse(const Where& where, std::string_view problem);

/// Reads and writes one type. The generated code has one for each model.
template <class T>
struct Codec;

template <>
struct Codec<std::string> {
  static std::string read(const Json& json, const Where& where);
  static Json write(const std::string& value) { return value; }
};
template <>
struct Codec<Secret> {
  static Secret read(const Json& json, const Where& where);
  static Json write(const Secret& value) { return value.reveal(); }
};
template <>
struct Codec<bool> {
  static bool read(const Json& json, const Where& where);
  static Json write(bool value) { return value; }
};
template <>
struct Codec<std::int64_t> {
  static std::int64_t read(const Json& json, const Where& where);
  static Json write(std::int64_t value) { return value; }
};
template <>
struct Codec<Timestamp> {
  static Timestamp read(const Json& json, const Where& where);
  static Json write(Timestamp value);
};
template <>
struct Codec<Json> {
  static Json read(const Json& json, const Where&) { return json; }
  static Json write(const Json& value) { return value; }
};

template <class T>
struct Codec<std::vector<T>> {
  static std::vector<T> read(const Json& json, const Where& where) {
    if (json.type() != Json::Type::array) refuse(where, "must be a list");
    std::vector<T> values;
    values.reserve(json.as_array().size());
    for (const Json& item : json.as_array()) values.push_back(Codec<T>::read(item, where));
    return values;
  }
  static Json write(const std::vector<T>& values) {
    JsonArray items;
    items.reserve(values.size());
    for (const T& value : values) items.push_back(Codec<T>::write(value));
    return items;
  }
};

template <class T>
struct Codec<std::map<std::string, T>> {
  static std::map<std::string, T> read(const Json& json, const Where& where) {
    if (json.type() != Json::Type::object) refuse(where, "must be an object");
    std::map<std::string, T> values;
    for (const auto& [name, value] : json.as_object()) {
      values.emplace(name, Codec<T>::read(value, where));
    }
    return values;
  }
  static Json write(const std::map<std::string, T>& values) {
    JsonObject members;
    for (const auto& [name, value] : values) members.emplace(name, Codec<T>::write(value));
    return members;
  }
};

template <>
struct Codec<JsonObject> {
  static JsonObject read(const Json& json, const Where& where);
  static Json write(const JsonObject& value) { return value; }
};

/// Reads the fields of one object. A field that nobody asks for is ignored.
class ObjectReader {
 public:
  ObjectReader(const Json& json, std::string_view model);

  /// A field that is missing or null throws.
  template <class T>
  void required(std::string_view name, T& out) const {
    const Where where{model_, name};
    const Json* value = find(name);
    if (value == nullptr) refuse(where, "is missing");
    out = Codec<T>::read(*value, where);
  }
  /// A field that can be null, but is always there: only a missing one throws.
  template <class T>
  void required_or_null(std::string_view name, std::optional<T>& out) const {
    if (members_->find(name) == members_->end()) refuse(Where{model_, name}, "is missing");
    optional(name, out);
  }
  /// A field that is missing or null is empty.
  template <class T>
  void optional(std::string_view name, std::optional<T>& out) const {
    if (const Json* value = find(name)) out = Codec<T>::read(*value, Where{model_, name});
  }
  /// For a model that is also sent. Null is not kept: sending the model back must not clear what
  /// somebody else set in the meantime.
  template <class T, bool Clearable>
  void optional(std::string_view name, Field<T, Clearable>& out) const {
    if (const Json* value = find(name)) out = Codec<T>::read(*value, Where{model_, name});
  }
  /// A field that is missing or null keeps the default of the model.
  template <class T>
  void defaulted(std::string_view name, T& out) const {
    if (const Json* value = find(name)) out = Codec<T>::read(*value, Where{model_, name});
  }

 private:
  /// Returns null for a field that is missing or null.
  [[nodiscard]] const Json* find(std::string_view name) const;

  const JsonObject* members_;
  std::string_view model_;
};

/// Writes the fields of one object.
class ObjectWriter {
 public:
  /// `model` is for the texts of add_required and require_text.
  explicit ObjectWriter(std::string_view model) : model_(model) {}

  template <class T>
  void add(std::string_view name, const T& value) {
    members_.emplace(name, Codec<T>::write(value));
  }
  template <class T, bool Clearable>
  void add(std::string_view name, const Field<T, Clearable>& field) {
    if (field.value()) {
      members_.emplace(name, Codec<T>::write(*field.value()));
    } else if (field.is_null()) {
      members_.emplace(name, nullptr);
    }
  }
  /// For a required field where null clears what the API has: the caller must say which one. Throws
  /// std::invalid_argument for a field that is not set.
  template <class T>
  void add_required(std::string_view name, const Field<T, true>& field) {
    if (!field.is_set()) refuse_unset(name);
    add(name, field);
  }
  /// For any other required field that can be null: writes null for a field that is not set.
  template <class T, bool Clearable>
  void add_or_null(std::string_view name, const Field<T, Clearable>& field) {
    members_.emplace(name, field.value() ? Codec<T>::write(*field.value()) : Json());
  }
  /// For the one field that the API needs although it has a default, no_direct_roles_on_object:
  /// writes `otherwise` for a field that is not set.
  template <class T, bool Clearable>
  void add_or(std::string_view name, const Field<T, Clearable>& field, const T& otherwise) {
    members_.emplace(name, Codec<T>::write(field.value().value_or(otherwise)));
  }
  /// For a key or an ID, before it is added: throws std::invalid_argument for a blank one. A
  /// field that is not set, or null, passes.
  void require_text(std::string_view name, const std::string& text) const {
    if (is_blank(text)) refuse_blank(name, "Give it a value");
  }
  template <bool Clearable>
  void require_text(std::string_view name, const Field<std::string, Clearable>& field) const {
    constexpr std::string_view what_to_do =
        Clearable ? "Give it a value, or nullptr to clear it" : "Give it a value, or leave it out";
    if (field.value() && is_blank(*field.value())) refuse_blank(name, what_to_do);
  }
  [[nodiscard]] Json finish() { return std::move(members_); }

 private:
  /// Throws "UserInviteUpdate.key is not set. Assign a value, or nullptr to clear it".
  [[noreturn]] void refuse_unset(std::string_view name) const;
  /// Throws such as "UserRoleCreate.tenant is blank. Give it a value, or leave it out".
  [[noreturn]] void refuse_blank(std::string_view name, std::string_view what_to_do) const;

  std::string_view model_;
  JsonObject members_;
};

}  // namespace permit::detail

#endif  // PERMIT_JSON_CODEC_H
