#ifndef PERMIT_CHECKS_H
#define PERMIT_CHECKS_H

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/json.h>

namespace permit {

/// The user of a check. A text is the key of the user.
struct User {
  User(std::string user_key) : key(std::move(user_key)) {}
  User(std::string_view user_key) : key(user_key) {}
  User(const char* user_key) : key(detail::text_of(user_key)) {}

  std::string key;
  std::optional<std::string> first_name{};
  std::optional<std::string> last_name{};
  std::optional<std::string> email{};
  /// They count for this call only, and win over the stored attributes.
  JsonObject attributes{};
};

/// The resource of a check: a type, or one object of a type.
struct Resource {
  /// Takes `document` for the type, or `document:readme` for the object `readme`. The first colon
  /// splits. The check refuses a blank type or key, so `document:` never means the whole type.
  Resource(std::string_view type_or_object);
  Resource(const std::string& type_or_object) : Resource(std::string_view(type_or_object)) {}
  Resource(const char* type_or_object) : Resource(detail::text_of(type_or_object)) {}
  Resource(std::string_view resource_type, std::string_view object_key)
      : type(resource_type), key(object_key) {}

  std::string type;
  std::optional<std::string> key{};
  /// If it is not set, the check uses the default tenant of the client.
  std::optional<std::string> tenant{};
  JsonObject attributes{};
  JsonObject context{};
};

/// One check of Client::bulk_check.
struct CheckRequest {
  CheckRequest(User who, std::string what, Resource on, JsonObject with = {})
      : user(std::move(who)),
        action(std::move(what)),
        resource(std::move(on)),
        context(std::move(with)) {}

  User user;
  std::string action;
  Resource resource;
  JsonObject context{};
};

/// The answer to one check of Client::bulk_check.
struct Decision {
  bool allowed = false;
};

struct TenantDetails {
  std::string key{};
  JsonObject attributes{};
};

struct ResourceDetails {
  std::string type{};
  std::string key{};
  JsonObject attributes{};
};

/// What a user may do on one tenant or one object.
struct ObjectPermissions {
  std::vector<std::string> permissions{};
  std::vector<std::string> roles{};
  std::optional<TenantDetails> tenant{};
  std::optional<ResourceDetails> resource{};
};

/// The question of Client::get_user_permissions. A filter that is not set does not filter, and an
/// empty one throws.
struct UserPermissionsQuery {
  explicit UserPermissionsQuery(User who) : user(std::move(who)) {}

  User user;
  std::optional<std::vector<std::string>> tenants{};
  /// Objects, such as `document:readme`.
  std::optional<std::vector<std::string>> resources{};
  std::optional<std::vector<std::string>> resource_types{};
  JsonObject context{};
};

struct AuthorizedUserAssignment {
  std::string user{};
  std::string tenant{};
  std::string resource{};
  std::string role{};
};

struct AuthorizedUsers {
  std::string resource{};
  std::string tenant{};
  std::map<std::string, std::vector<AuthorizedUserAssignment>> users{};
};

/// A role assignment that the PDP holds.
struct LocalRoleAssignment {
  std::string user{};
  std::string role{};
  std::string tenant{};
  std::optional<std::string> resource_instance{};
};

struct LocalRoleAssignmentListOptions {
  int page = 1;
  std::optional<int> per_page{};
  std::optional<std::string> user{};
  std::optional<std::string> role{};
  std::optional<std::string> tenant{};
  std::optional<std::string> resource{};
  std::optional<std::string> resource_instance{};
};

}  // namespace permit

#endif  // PERMIT_CHECKS_H
