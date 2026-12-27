#include "checks/decisions.h"

#include <iterator>
#include <stdexcept>
#include <utility>

#include "json/text.h"

namespace permit::detail {
namespace {

[[noreturn]] void refuse(std::string_view operation, std::string_view problem) {
  throw std::invalid_argument(std::string(operation).append(": ").append(problem));
}

void add_object(JsonObject& body, const char* name, const JsonObject& object) {
  if (!object.empty()) body.emplace(name, object);
}

JsonObject merge(JsonObject shared, const JsonObject& own) {
  for (const auto& [name, value] : own) {
    Json& merged = shared[name];
    const bool are_objects =
        merged.type() == Json::Type::object && value.type() == Json::Type::object;
    merged = are_objects ? Json(merge(merged.as_object(), value.as_object())) : value;
  }
  return shared;
}

}  // namespace

void add_context(JsonObject& body, const JsonObject& of_client, const JsonObject& of_call) {
  add_object(body, "context", merge(of_client, of_call));
}

void require_resource_type(std::string_view operation, std::string_view type) {
  require_text(operation, "resource.type", type);
  if (type.find(':') != std::string_view::npos) {
    refuse(operation, "resource.type has a colon, which the key of a type cannot have");
  }
}

// Bodies

void Questions::require_user_and_action(const User& user, std::string_view action) const {
  require_text(operation_, "user.key", user.key);
  require_text(operation_, "action", action);
}

std::string Questions::tenant_of(const Resource& resource) const {
  if (resource.tenant) return *resource.tenant;
  if (settings_->default_tenant) return *settings_->default_tenant;
  refuse(operation_,
         "the resource has no tenant, and the client has no default tenant. Set Resource::tenant");
}

JsonObject Questions::check(const User& user, std::string_view action, const Resource& resource,
                            const JsonObject& context) const {
  require_user_and_action(user, action);
  return finish(
      {{"user", write(user)}, {"action", action}, {"resource", write_in_tenant(resource)}},
      context);
}

JsonObject Questions::check_in_all_tenants(const User& user, std::string_view action,
                                           const Resource& resource,
                                           const JsonObject& context) const {
  require_user_and_action(user, action);
  // The PDP puts each tenant only into the tenant of the resource, so a copy in the context would
  // name another one.
  const std::optional<std::string>& tenant =
      resource.tenant ? resource.tenant : settings_->default_tenant;
  return finish({{"user", write(user)},
                 {"action", action},
                 {"resource", write(resource, tenant, resource.context)}},
                context);
}

JsonObject Questions::check_url(const User& user, std::string_view http_method,
                                std::string_view url, std::string_view tenant,
                                const JsonObject& context) const {
  require_text(operation_, "http_method", http_method);
  require_text(operation_, "url", url);
  require_text(operation_, "tenant", tenant);
  return finish(
      {{"user", write(user)}, {"http_method", http_method}, {"url", url}, {"tenant", tenant}},
      context);
}

JsonObject Questions::get_user_tenants(const User& user, const JsonObject& context) const {
  return finish({{"user", write(user)}}, context);
}

JsonObject Questions::get_user_permissions(const UserPermissionsQuery& query) const {
  JsonObject body{{"user", write(query.user)}};
  add_filter(body, "tenants", query.tenants);
  add_filter(body, "resources", query.resources);
  add_filter(body, "resource_types", query.resource_types);
  return finish(std::move(body), query.context);
}

JsonObject Questions::get_authorized_users(std::string_view action, const Resource& resource,
                                           const JsonObject& context) const {
  require_text(operation_, "action", action);
  return finish({{"action", action}, {"resource", write_in_tenant(resource)}}, context);
}

JsonObject Questions::write(const User& user) const {
  require_text(operation_, "user.key", user.key);
  JsonObject body{{"key", user.key}};
  if (user.first_name) body.emplace("first_name", *user.first_name);
  if (user.last_name) body.emplace("last_name", *user.last_name);
  if (user.email) body.emplace("email", *user.email);
  add_object(body, "attributes", user.attributes);
  return body;
}

JsonObject Questions::write_in_tenant(const Resource& resource) const {
  const std::string tenant = tenant_of(resource);
  JsonObject context = resource.context;
  context.emplace("tenant", tenant);
  return write(resource, tenant, context);
}

JsonObject Questions::write(const Resource& resource, const std::optional<std::string>& tenant,
                            const JsonObject& context) const {
  require_resource_type(operation_, resource.type);
  JsonObject body{{"type", resource.type}};
  if (resource.key) {
    // The PDP takes an empty key for the whole type.
    require_text(operation_, "resource.key", *resource.key);
    body.emplace("key", *resource.key);
  }
  if (tenant) {
    require_text(operation_, "resource.tenant", *tenant);
    body.emplace("tenant", *tenant);
  }
  add_object(body, "attributes", resource.attributes);
  add_object(body, "context", context);
  return body;
}

void Questions::add_filter(JsonObject& body, std::string_view name,
                           const std::optional<std::vector<std::string>>& keys) const {
  if (!keys) return;
  if (keys->empty()) {
    refuse(operation_, std::string(name).append(" is empty. Leave it out to get everything"));
  }
  for (const std::string& key : *keys) require_text(operation_, name, key);
  body.emplace(name, JsonArray(keys->begin(), keys->end()));
}

JsonObject Questions::finish(JsonObject body, const JsonObject& context) const {
  add_context(body, settings_->context, context);
  return body;
}

// Replies

Decision Codec<Decision>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "Decision");
  Decision decision;
  in.required("allow", decision.allowed);
  return decision;
}

TenantDetails Codec<TenantDetails>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "TenantDetails");
  TenantDetails tenant;
  in.required("key", tenant.key);
  in.defaulted("attributes", tenant.attributes);
  return tenant;
}

ResourceDetails Codec<ResourceDetails>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "ResourceDetails");
  ResourceDetails resource;
  in.required("type", resource.type);
  in.required("key", resource.key);
  in.defaulted("attributes", resource.attributes);
  return resource;
}

ObjectPermissions Codec<ObjectPermissions>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "ObjectPermissions");
  ObjectPermissions found;
  in.required("permissions", found.permissions);
  in.defaulted("roles", found.roles);
  in.optional("tenant", found.tenant);
  in.optional("resource", found.resource);
  return found;
}

AuthorizedUserAssignment Codec<AuthorizedUserAssignment>::read(const Json& json,
                                                               const Where& /*where*/) {
  const ObjectReader in(json, "AuthorizedUserAssignment");
  AuthorizedUserAssignment assignment;
  in.required("user", assignment.user);
  in.required("tenant", assignment.tenant);
  in.required("resource", assignment.resource);
  in.required("role", assignment.role);
  return assignment;
}

AuthorizedUsers Codec<AuthorizedUsers>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "AuthorizedUsers");
  AuthorizedUsers found;
  in.required("resource", found.resource);
  in.required("tenant", found.tenant);
  in.required("users", found.users);
  // Nothing allows a user who has no assignment.
  for (auto user = found.users.begin(); user != found.users.end();) {
    user = user->second.empty() ? found.users.erase(user) : std::next(user);
  }
  return found;
}

LocalRoleAssignment Codec<LocalRoleAssignment>::read(const Json& json, const Where& /*where*/) {
  const ObjectReader in(json, "LocalRoleAssignment");
  LocalRoleAssignment assignment;
  in.required("user", assignment.user);
  in.required("role", assignment.role);
  in.required("tenant", assignment.tenant);
  in.optional("resource_instance", assignment.resource_instance);
  return assignment;
}

std::vector<Decision> read_decisions(const Json& json, std::size_t checks) {
  const ObjectReader in(json, "BulkDecision");
  std::vector<Decision> decisions;
  in.required("allow", decisions);
  if (decisions.size() == checks) return decisions;
  std::string problem = "the reply has " + std::to_string(decisions.size()) + " decisions for " +
                        std::to_string(checks) +
                        " checks. If you run the PDP yourself, check its version and its logs";
  if (decisions.empty()) {
    problem += ". A container older than 0.9.0 gives none until its policy is loaded";
  }
  throw InvalidReply(problem);
}

std::vector<TenantDetails> read_allowed_tenants(const Json& json) {
  const ObjectReader in(json, "AllowedTenants");
  JsonArray entries;
  in.required("allowed_tenants", entries);
  std::vector<TenantDetails> allowed;
  for (const Json& entry : entries) {
    const ObjectReader decision(entry, "TenantDecision");
    bool allows = false;
    TenantDetails tenant;
    decision.required("allow", allows);
    decision.required("tenant", tenant);
    // A custom policy can list a tenant that it denies.
    if (allows) allowed.push_back(std::move(tenant));
  }
  return allowed;
}

}  // namespace permit::detail
