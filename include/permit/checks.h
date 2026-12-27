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
///
///     permit::User user = "john@example.com";
///     user.attributes = {{"department", "finance"}};
struct User {
  /// Takes the key of the user in Permit, which is sent unchanged.
  User(std::string user_key) : key(std::move(user_key)) {}
  /// Takes the key of the user in Permit, which is sent unchanged.
  User(std::string_view user_key) : key(user_key) {}
  /// Takes the key of the user in Permit, which is sent unchanged. Throws std::invalid_argument for
  /// a null pointer.
  User(const char* user_key) : key(detail::text_of(user_key)) {}

  /// The key of the user. A blank one throws in the call.
  std::string key;
  /// Only your own policy code can read it.
  std::optional<std::string> first_name{};
  /// Only your own policy code can read it.
  std::optional<std::string> last_name{};
  /// Only your own policy code can read it. To change the email that attribute-based rules read,
  /// update the user in Permit.
  std::optional<std::string> email{};
  /// Attributes for attribute-based rules. They count for this call only.
  ///
  /// In the PDP container, they win over the stored attributes of the same name. If both are
  /// objects, they are merged: a name that the new object leaves out keeps its stored value. Send
  /// an ID of more than 18 digits as text.
  JsonObject attributes{};
};

/// The resource of a check: a type, or one object of a type.
///
///     permit::Resource budget("document", "budget");
///     budget.tenant = "acme";
struct Resource {
  /// Takes `document` for the type, or `document:readme` for the object `readme`. The first colon
  /// splits. The check refuses a blank type or key, so `document:` never means the whole type.
  Resource(std::string_view type_or_object);
  /// Takes `document` or `document:readme`, as the constructor above.
  Resource(const std::string& type_or_object) : Resource(std::string_view(type_or_object)) {}
  /// Takes `document` or `document:readme`, as the constructor above. Throws std::invalid_argument
  /// for a null pointer.
  Resource(const char* type_or_object) : Resource(detail::text_of(type_or_object)) {}
  /// Takes the type and the key of one object. The key can have a colon.
  Resource(std::string_view resource_type, std::string_view object_key)
      : type(resource_type), key(object_key) {}
  /// Takes the type and the key of one object, as the constructor above. Throws
  /// std::invalid_argument if the key is a null pointer.
  Resource(std::string_view resource_type, const char* object_key)
      : type(resource_type), key(detail::text_of(object_key)) {}

  /// The key of the resource type, such as `document`.
  std::string type;
  /// The key of the object. Without it, the check is about the whole type, and the roles that a
  /// user has on one object do not count.
  std::optional<std::string> key{};
  /// If it is not set, the check uses the default tenant of the client.
  ///
  /// The PDP counts the roles that the user has in this tenant, and does not compare it with the
  /// tenant of the stored object. Take it from your own data, not from the request.
  std::optional<std::string> tenant{};
  /// Attributes for attribute-based rules. They count for this call only, as User::attributes.
  JsonObject attributes{};
  /// A context that only your own policy code can read. The conditions of user sets and resource
  /// sets read neither this context nor that of the call. The client adds the tenant with the name
  /// `tenant`, unless the context has that name or the call is Client::check_in_all_tenants.
  JsonObject context{};
};

/// One check of Client::bulk_check.
struct CheckRequest {
  /// Takes the arguments of Client::check.
  CheckRequest(User who, std::string what, Resource on, JsonObject with = {})
      : user(std::move(who)),
        action(std::move(what)),
        resource(std::move(on)),
        context(std::move(with)) {}

  /// Who acts.
  User user;
  /// The key of the action, such as `read`.
  std::string action;
  /// The object or the resource type.
  Resource resource;
  /// What your own policy code can read. The conditions of user sets and resource sets do not read
  /// it. It is merged with the context of the client, and wins for the same name.
  JsonObject context{};
};

/// The answer to one check of Client::bulk_check.
struct Decision {
  /// True if the PDP allows the action, and false if it denies it.
  bool allowed = false;
};

/// A tenant in a reply of the PDP.
struct TenantDetails {
  /// The key of the tenant.
  std::string key{};
  /// The attributes that the PDP knows.
  JsonObject attributes{};
};

/// An object of a resource type in a reply of the PDP.
struct ResourceDetails {
  /// The key of the resource type, such as `document`.
  std::string type{};
  /// The key of the object.
  std::string key{};
  /// The attributes that the PDP knows.
  JsonObject attributes{};
};

/// What a user may do on one tenant or one object.
struct ObjectPermissions {
  /// The permissions, each with its resource type, such as `document:read`.
  std::vector<std::string> permissions{};
  /// The roles of the user in the tenant or on the object. The cloud PDP can write a tenant role as
  /// `__tenant#viewer`.
  std::vector<std::string> roles{};
  /// The tenant, or the tenant of the object. It is not set if the reply does not name it.
  std::optional<TenantDetails> tenant{};
  /// The object. It is not set for the permissions in a tenant, and can be missing for an object on
  /// which only attribute-based rules allow something.
  std::optional<ResourceDetails> resource{};
};

/// The question of Client::get_user_permissions. A filter that is an empty list throws.
/// `std::nullopt` and `{}` do not filter.
///
///     permit::UserPermissionsQuery query("john@example.com");
///     query.resource_types = {"document", "__tenant"};
struct UserPermissionsQuery {
  /// Asks for all permissions of a user.
  explicit UserPermissionsQuery(User who) : user(std::move(who)) {}

  /// Who acts.
  User user;
  /// Only these tenants. The filter narrows the result, and is not a permission check: before you
  /// use an entry for one tenant, compare the key of ObjectPermissions::tenant with it.
  std::optional<std::vector<std::string>> tenants{};
  /// Objects, such as `document:readme`, or `__tenant:acme` for a tenant. What a role in a tenant
  /// allows is listed under the tenant, and not under each object.
  std::optional<std::vector<std::string>> resources{};
  /// Resource types, such as `document`. What the roles in a tenant allow is listed under the
  /// tenant, whose type is `__tenant`. Without this type, the result leaves it out, also for
  /// objects of the other types.
  std::optional<std::vector<std::string>> resource_types{};
  /// Can have `enable_abac_user_permissions`, as Client::get_user_permissions says.
  /// Attribute-based rules are decided without this context. It is merged with the context of the
  /// client, and wins for the same name.
  JsonObject context{};
};

/// A role that allows a user what Client::get_authorized_users asks about.
struct AuthorizedUserAssignment {
  /// The key of the user.
  std::string user{};
  /// The key of the tenant.
  std::string tenant{};
  /// The object that the role is on, such as `document:readme`.
  std::string resource{};
  /// The role, such as `document#viewer`.
  std::string role{};
};

/// The users who may do an action on a resource.
struct AuthorizedUsers {
  /// The resource that the PDP decided about: an object such as `document:readme`, or a type such
  /// as `document:*`.
  std::string resource{};
  /// The key of the tenant that the PDP decided about.
  std::string tenant{};
  /// What allows each user, by the key of the user. It is empty if the PDP finds nobody.
  std::map<std::string, std::vector<AuthorizedUserAssignment>> users{};
};

/// A role assignment that the PDP container holds.
struct LocalRoleAssignment {
  /// The key of the user.
  std::string user{};
  /// The key of the role.
  std::string role{};
  /// The key of the tenant.
  std::string tenant{};
  /// The object that the role is on, such as `document:readme`. It is not set for a role in the
  /// tenant.
  std::optional<std::string> resource_instance{};
};
/// Compares every field.
bool operator==(const LocalRoleAssignment& left, const LocalRoleAssignment& right);
/// Compares every field.
bool operator!=(const LocalRoleAssignment& left, const LocalRoleAssignment& right);

/// Which role assignments of the PDP container to list, and which page of them. A filter that is
/// not set does not filter, and a blank one throws.
struct LocalRoleAssignmentListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of items on a page. The container gives 30 if it is not set, and at most 100.
  std::optional<int> per_page{};
  /// Only the role assignments of this user.
  std::optional<std::string> user{};
  /// Only the assignments of this role.
  std::optional<std::string> role{};
  /// Only the role assignments in this tenant.
  std::optional<std::string> tenant{};
  /// Only the role assignments on objects of this resource type, such as `document`.
  std::optional<std::string> resource{};
  /// Only the role assignments on this object, such as `document:readme`.
  std::optional<std::string> resource_instance{};
};

}  // namespace permit

#endif  // PERMIT_CHECKS_H
