#include "core/call.h"

#include <stdexcept>

#include "json/text.h"

namespace permit::detail {
namespace {

Call call_to(Call::Target target, const Route& route,
             std::initializer_list<std::string_view> keys) {
  return Call{route, target, {keys.begin(), keys.end()}};
}

bool is_one_value(const Json& value) {
  return value.type() == Json::Type::string || value.type() == Json::Type::number ||
         value.type() == Json::Type::boolean;
}

[[noreturn]] void refuse(std::string_view operation, std::string_view name,
                         std::string_view problem) {
  std::string message(operation);
  message.append(": ").append(name).append(problem);
  throw std::invalid_argument(message);
}

void require_utf8(std::string_view operation, std::string_view name, std::string_view text) {
  if (!is_valid_utf8(text)) refuse(operation, name, " is not valid UTF-8");
}

}  // namespace

Query& Query::add(std::string_view name, const std::optional<std::string>& value) {
  if (!value) return *this;
  require_utf8(operation_, name, *value);
  items_.emplace_back(name, *value);
  return *this;
}

Query& Query::add_key(std::string_view name, const std::optional<std::string>& value) {
  if (value && is_blank(*value)) {
    refuse(operation_, name, " is blank. Give it a value, or leave it out");
  }
  return add(name, value);
}

Query& Query::add_keys(std::string_view name,
                       const std::optional<std::vector<std::string>>& values) {
  if (!values) return *this;
  if (values->empty()) refuse(operation_, name, " is empty. Leave it out to get everything");
  for (const std::string& value : *values) add_key(name, value);
  return *this;
}

Query& Query::add_number(std::string_view name, const std::optional<std::int64_t>& value) {
  if (value) items_.emplace_back(name, std::to_string(*value));
  return *this;
}

Query& Query::add_flag(std::string_view name, bool value) {
  if (value) items_.emplace_back(name, "true");
  return *this;
}

Query& Query::add_attributes(const JsonObject& attributes) {
  for (const auto& [name, value] : attributes) {
    require_text(operation_, "a name in attributes", name);
    const std::string place = "attributes." + one_line(name);
    if (!is_one_value(value)) {
      refuse(operation_, place,
             " is a list, an object or null. A filter takes a text, a number, true or false");
    }
    add("attr_" + name, filter_text(value));
  }
  return *this;
}

Call Call::to_api(const Route& route, std::initializer_list<std::string_view> keys) {
  return call_to(Target::api, route, keys);
}
Call Call::in_scope(const Route& route, std::initializer_list<std::string_view> keys) {
  return call_to(Target::api_in_scope, route, keys);
}
Call Call::fact(const Route& route, std::initializer_list<std::string_view> keys) {
  return call_to(Target::fact, route, keys);
}
Call Call::to_pdp(const Route& route) { return call_to(Target::pdp, route, {}); }

std::string seconds_text(std::chrono::milliseconds time) {
  std::string text = std::to_string(time.count() / 1000);
  std::string fraction = std::to_string(time.count() % 1000);
  if (fraction == "0") return text;
  fraction.insert(0, 3 - fraction.size(), '0');
  fraction.erase(fraction.find_last_not_of('0') + 1);
  return text.append(".").append(fraction);
}

}  // namespace permit::detail
