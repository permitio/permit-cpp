#include "conformance/calls.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace permit::test {

using nlohmann::json;

Arguments::Arguments(json args) : args_(std::move(args)) {
  if (!args_.is_object()) throw UsageError("the arguments are no object");
}

std::string Arguments::path(const char* name) {
  return read<std::string>(find("path", name), name);
}

Secret Arguments::token() { return read<Secret>(find("token"), "token"); }

void Arguments::query(const char* name, bool& out) {
  if (const json* value = find("query", name)) out = read<bool>(value, name);
}

std::optional<std::chrono::milliseconds> Arguments::wait() {
  const json* const value = find("query", "wait");
  if (value == nullptr) return std::nullopt;
  is_broken_ = true;
  if (!value->is_number()) refuse_type(*value);
  const std::chrono::duration<double> seconds(value->get<double>());
  // A time of the standard library has an end, and a number of a case has none.
  if (std::abs(seconds.count()) > 1e9) throw Unsupported("typed");
  is_broken_ = false;
  return std::chrono::round<std::chrono::milliseconds>(seconds);
}

void Arguments::attributes(JsonObject& out) {
  constexpr std::string_view prefix = "attr_";
  const auto filters = args_.find("query");
  if (filters == args_.end()) return;
  for (const auto& filter : filters->items()) {
    const std::string& name = filter.key();
    if (name.rfind(prefix, 0) != 0) continue;
    out.emplace(name.substr(prefix.size()), read<Json>(find("query", name.c_str()), name));
  }
}

std::optional<int> Arguments::number(const char* name) {
  const json* const value = find("query", name);
  if (value == nullptr) return std::nullopt;
  const auto number = read<std::int64_t>(value, name);
  if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) {
    is_broken_ = true;
    throw Unsupported("typed");
  }
  return static_cast<int>(number);
}

void Arguments::require_all_read() const {
  if (!is_broken_) require_read(args_, Pointer());
}

void Arguments::require_read(const json& value, const Pointer& place) const {
  const std::string name = place.to_string();
  if (read_.count(name) != 0) return;
  // These only hold arguments, so nothing is lost if they are empty.
  const bool holds_arguments = name.empty() || name == "/path" || name == "/query";
  if (!value.is_object() || (value.empty() && !holds_arguments)) {
    throw UsageError("the call does not read the argument " + name);
  }
  for (const auto& member : value.items()) require_read(member.value(), place / member.key());
}

void Arguments::refuse_missing(std::string_view name) {
  throw UsageError(std::string("the case has no argument ").append(name));
}

const json* Arguments::find(const char* part, const char* name) {
  Pointer place;
  place.push_back(part);
  if (name != nullptr) place.push_back(name);
  return find(place);
}

const json* Arguments::find_in_body(std::string_view key) {
  Pointer place("/body");
  while (!key.empty()) {
    const std::size_t end = std::min(key.find('.'), key.size());
    place.push_back(std::string(key.substr(0, end)));
    key.remove_prefix(std::min(end + 1, key.size()));
  }
  return find(place);
}

const json* Arguments::find(const Pointer& place) {
  if (!args_.contains(place)) return nullptr;
  read_.insert(place.to_string());
  return &args_.at(place);
}

void add_all(Calls& calls) {
  add_access_requests(calls);
  add_api_keys(calls);
  add_audit_logs(calls);
  add_auth_zen(calls);
  add_condition_set_rules(calls);
  add_condition_sets(calls);
  add_elements(calls);
  add_elements_configs(calls);
  add_environments(calls);
  add_groups(calls);
  add_pdps(calls);
  add_permit(calls);
  add_policy_guards(calls);
  add_projects(calls);
  add_proxy_configs(calls);
  add_relationship_tuples(calls);
  add_resource_action_groups(calls);
  add_resource_actions(calls);
  add_resource_attributes(calls);
  add_resource_instances(calls);
  add_resource_relations(calls);
  add_resource_roles(calls);
  add_resources(calls);
  add_role_assignments(calls);
  add_roles(calls);
  add_tenants(calls);
  add_user_attributes(calls);
  add_user_invites(calls);
  add_users(calls);
}

}  // namespace permit::test
