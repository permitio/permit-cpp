#include "core/error_body.h"

#include <array>
#include <utility>

#include "json/body.h"
#include "json/codec.h"

namespace permit::detail {
namespace {

/// Returns the member of an object, or null if it has none.
const Json* find(const JsonObject& members, std::string_view name) {
  const auto found = members.find(name);
  return found == members.end() ? nullptr : &found->second;
}

std::optional<std::string> text(const JsonObject& members, std::string_view name) {
  const Json* value = find(members, name);
  if (value == nullptr || value->type() != Json::Type::string) return std::nullopt;
  return value->as_string();
}

std::optional<std::string> first_text(const JsonObject& members, std::string_view name,
                                      std::string_view other_name) {
  if (std::optional<std::string> found = text(members, name)) return found;
  return text(members, other_name);
}

/// Returns a place such as `["body", 0, "email"]` as `body.0.email`.
std::string location_of(const JsonObject& members) {
  const Json* place = find(members, "loc");
  if (place == nullptr) place = find(members, "location");
  if (place == nullptr || place->type() != Json::Type::array) {
    return text(members, "reference").value_or("");
  }
  std::string location;
  for (const Json& part : place->as_array()) {
    const bool is_number = part.type() == Json::Type::number;
    if (!is_number && part.type() != Json::Type::string) continue;
    if (!location.empty()) location += '.';
    location += is_number ? part.number_text() : part.as_string();
  }
  return location;
}

void add_field(std::vector<FieldError>& fields, const Json& value) {
  if (value.type() != Json::Type::object) return;
  const JsonObject& members = value.as_object();
  std::optional<std::string> message = first_text(members, "msg", "message");
  if (!message) return;
  fields.push_back(
      {location_of(members), *std::move(message), first_text(members, "type", "code")});
}

/// Reads a list of fields, or an object that has them with names such as `error-0`.
void add_fields(std::vector<FieldError>& fields, const Json& value) {
  if (value.type() == Json::Type::array) {
    for (const Json& item : value.as_array()) add_field(fields, item);
  } else if (value.type() == Json::Type::object) {
    constexpr std::string_view start = "error-";
    for (const auto& [name, member] : value.as_object()) {
      if (std::string_view(name).substr(0, start.size()) == start) add_field(fields, member);
    }
  }
}

/// The members of `detail` and `additional_info` that can have fields, such as
/// `{"errors": {"error-0": {...}}}` or `{"reports": [{...}]}`.
constexpr std::array<std::string_view, 3> names_of_fields{"error", "errors", "reports"};

void add_inner_fields(std::vector<FieldError>& fields, const JsonObject& members) {
  for (const std::string_view name : names_of_fields) {
    if (const Json* value = find(members, name)) add_fields(fields, *value);
  }
}

/// Reads a detail with fields, or with a text as in `{"error": "why"}`.
void read_inner(ErrorBody& result, const JsonObject& members) {
  for (const std::string_view name : names_of_fields) {
    if (!result.message) result.message = text(members, name);
  }
  add_inner_fields(result.fields, members);
}

void read_detail(ErrorBody& result, const Json& detail) {
  switch (detail.type()) {
    case Json::Type::string:
      if (!result.message) result.message = detail.as_string();
      break;
    case Json::Type::array:
      add_fields(result.fields, detail);
      break;
    case Json::Type::object:
      read_inner(result, detail.as_object());
      break;
    case Json::Type::null:
    case Json::Type::boolean:
    case Json::Type::number:
      break;
  }
}

ErrorBody read_members(const JsonObject& members) {
  ErrorBody result;
  result.id = text(members, "id");
  result.title = text(members, "title");
  result.code = text(members, "error_code");
  result.message = text(members, "message");
  if (const Json* detail = find(members, "detail")) {
    read_detail(result, *detail);
    result.is_unknown_path = members.size() == 1 && *detail == Json("Not Found");
  }
  if (const Json* info = find(members, "additional_info")) {
    result.additional_info = *info;
    if (info->type() == Json::Type::object) add_inner_fields(result.fields, info->as_object());
  }
  return result;
}

}  // namespace

ErrorBody read_error_body(std::string_view body) {
  try {
    const Json json = read_body(body);
    return json.type() == Json::Type::object ? read_members(json.as_object()) : ErrorBody{};
  } catch (const InvalidReply&) {
    // The status alone still says what failed.
    return {};
  }
}

}  // namespace permit::detail
