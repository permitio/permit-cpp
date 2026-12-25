#include "json/codec.h"

#include "json/number.h"

namespace permit::detail {
namespace {

std::string path_of(const Where& where) {
  std::string path(where.model);
  if (!where.field.empty()) path.append(".").append(where.field);
  return path;
}

}  // namespace

void refuse(const Where& where, std::string_view problem) {
  throw InvalidReply(path_of(where).append(" ").append(problem));
}

std::string Codec<std::string>::read(const Json& json, const Where& where) {
  if (json.type() != Json::Type::string) refuse(where, "must be a text");
  return json.as_string();
}

Secret Codec<Secret>::read(const Json& json, const Where& where) {
  return Secret(Codec<std::string>::read(json, where));
}

bool Codec<bool>::read(const Json& json, const Where& where) {
  if (json.type() != Json::Type::boolean) refuse(where, "must be true or false");
  return json.as_bool();
}

std::int64_t Codec<std::int64_t>::read(const Json& json, const Where& where) {
  if (json.type() != Json::Type::number) refuse(where, "must be an integer");
  const std::optional<std::int64_t> value = to_integer<std::int64_t>(json.number_text());
  if (!value) refuse(where, "must be an integer of up to 64 bits");
  return *value;
}

JsonObject Codec<JsonObject>::read(const Json& json, const Where& where) {
  if (json.type() != Json::Type::object) refuse(where, "must be an object");
  return json.as_object();
}

ObjectReader::ObjectReader(const Json& json, std::string_view model) : model_(model) {
  if (json.type() != Json::Type::object) refuse(Where{model, ""}, "must be an object");
  members_ = &json.as_object();
}

const Json* ObjectReader::find(std::string_view name) const {
  const auto member = members_->find(name);
  return member == members_->end() || member->second.is_null() ? nullptr : &member->second;
}

void ObjectWriter::refuse_unset(std::string_view name) const {
  throw std::invalid_argument(path_of(Where{model_, name}) +
                              " is not set. Assign a value, or nullptr to clear it");
}

void ObjectWriter::refuse_blank(std::string_view name, std::string_view what_to_do) const {
  throw std::invalid_argument(
      path_of(Where{model_, name}).append(" is blank. ").append(what_to_do));
}

}  // namespace permit::detail
