// What the checks send to the PDP, and what they take as an answer. docs/decisions.md has the
// rules.
#ifndef PERMIT_CHECKS_DECISIONS_H
#define PERMIT_CHECKS_DECISIONS_H

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <permit/checks.h>
#include <permit/json.h>

#include "client/settings.h"
#include "json/codec.h"

namespace permit::detail {

/// Writes the bodies of one operation. Each function throws std::invalid_argument, with the
/// operation and the name of the value, for a value that is blank, and for one that would ask for
/// something else than the caller means.
class Questions {
 public:
  /// The settings of the client have to live as long as this.
  Questions(std::string_view operation, const Settings& settings)
      : operation_(operation), settings_(&settings) {}

  void require_user_and_action(const User& user, std::string_view action) const;
  /// Returns the tenant that a check of the resource is in: its own, or the default one of the
  /// client. Throws if there is none.
  [[nodiscard]] std::string tenant_of(const Resource& resource) const;

  [[nodiscard]] JsonObject check(const User& user, std::string_view action,
                                 const Resource& resource, const JsonObject& context) const;
  [[nodiscard]] JsonObject check_in_all_tenants(const User& user, std::string_view action,
                                                const Resource& resource,
                                                const JsonObject& context) const;
  [[nodiscard]] JsonObject check_url(const User& user, std::string_view http_method,
                                     std::string_view url, std::string_view tenant,
                                     const JsonObject& context) const;
  [[nodiscard]] JsonObject get_user_tenants(const User& user, const JsonObject& context) const;
  [[nodiscard]] JsonObject get_user_permissions(const UserPermissionsQuery& query) const;
  [[nodiscard]] JsonObject get_authorized_users(std::string_view action, const Resource& resource,
                                                const JsonObject& context) const;

 private:
  [[nodiscard]] JsonObject write(const User& user) const;
  /// Writes a resource with its tenant, which is then also in the context of the resource.
  [[nodiscard]] JsonObject write_in_tenant(const Resource& resource) const;
  [[nodiscard]] JsonObject write(const Resource& resource, const std::optional<std::string>& tenant,
                                 const JsonObject& context) const;
  void add_filter(JsonObject& body, std::string_view name,
                  const std::optional<std::vector<std::string>>& keys) const;
  [[nodiscard]] JsonObject finish(JsonObject body, const JsonObject& context) const;

  std::string_view operation_;
  const Settings* settings_;
};

/// Adds the context of the client, merged with that of the call, which wins. Two objects under one
/// name are merged in the same way. An empty context is left out.
void add_context(JsonObject& body, const JsonObject& of_client, const JsonObject& of_call);

/// Throws std::invalid_argument for a blank type, and for one with a colon, such as `document:a`.
void require_resource_type(std::string_view operation, std::string_view type);

// The replies. Only `true` in the field that decides allows, and only `false` denies. Everything
// else throws InvalidReply.

template <>
struct Codec<Decision> {
  static Decision read(const Json& json, const Where& where);
};
template <>
struct Codec<TenantDetails> {
  static TenantDetails read(const Json& json, const Where& where);
};
template <>
struct Codec<ResourceDetails> {
  static ResourceDetails read(const Json& json, const Where& where);
};
template <>
struct Codec<ObjectPermissions> {
  static ObjectPermissions read(const Json& json, const Where& where);
};
template <>
struct Codec<AuthorizedUserAssignment> {
  static AuthorizedUserAssignment read(const Json& json, const Where& where);
};
template <>
struct Codec<AuthorizedUsers> {
  static AuthorizedUsers read(const Json& json, const Where& where);
};
template <>
struct Codec<LocalRoleAssignment> {
  static LocalRoleAssignment read(const Json& json, const Where& where);
};

/// Reads the reply of a bulk check, which must have one decision for each check.
std::vector<Decision> read_decisions(const Json& json, std::size_t checks);
/// Reads the tenants that allow. An entry that denies must be valid too.
std::vector<TenantDetails> read_allowed_tenants(const Json& json);

}  // namespace permit::detail

#endif  // PERMIT_CHECKS_DECISIONS_H
