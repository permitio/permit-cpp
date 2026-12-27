#ifndef PERMIT_SERVICES_USERS_H
#define PERMIT_SERVICES_USERS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/client_options.h>
#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of UsersService::list and UsersService::all. A filter that is not set,
/// which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument, except for
/// `role`.
struct UserListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of users on a page, at most 100. If it is not set, `list` reads 30, and `all` reads
  /// pages of 100.
  std::optional<int> per_page{};
  /// Lists only users whose key, email, first name or last name has this text, in upper or lower
  /// case.
  std::optional<std::string> search{};
  /// Where the text of `search` has to be. If it is not set, it can be anywhere, as with
  /// SearchOperator::contains.
  std::optional<SearchOperator> search_operator{};
  /// Lists only users who have this role in a tenant, by the key or the ID of the role. A role on a
  /// resource instance does not count.
  ///
  /// An empty text lists the users who have no role at all, also none on a resource instance.
  std::optional<std::string> role{};
  /// Whether UserInTenant::resource_instance_roles of each user has the roles on resource
  /// instances. Without it, that list is empty.
  bool include_resource_instance_roles = false;
};

/// What UsersService::sync did.
struct UserSyncResult {
  /// The user after the change.
  UserRead user{};
  /// True if the API created the user, and false if it changed one that existed.
  ///
  /// The client sends the request again after a lost reply, a server error or a conflict. If an
  /// earlier request created the user, this is false although the call created it. So do not rely
  /// on it for a step that must not be missed, such as a welcome message.
  bool created = false;
};

/// The users of an environment, and their roles. To list or change the roles of several users, see
/// RoleAssignmentsService.
///
/// A method that acts on one user takes the key or the ID of the user. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class UsersService {
 public:
  /// Returns one page of the users. `options` has the page and the filters:
  ///
  ///     permit::UserListOptions options;
  ///     options.role = "viewer";
  ///     options.per_page = 50;
  ///     const permit::Page<permit::UserRead> page = client.users().list(options);
  ///     for (const permit::UserRead& user : page.items) std::cout << user.key << '\n';
  [[nodiscard]] Page<UserRead> list(const UserListOptions& options = {}) const;
  /// Returns all users that match, from the page of the options on. Only a loop over them sends
  /// requests.
  ///
  ///     for (const permit::UserRead& user : client.users().all()) {
  ///       std::cout << user.key << ' ' << user.email.value_or("no email") << '\n';
  ///     }
  [[nodiscard]] Paged<UserRead> all(const UserListOptions& options = {}) const;

  /// Returns a user. Throws NotFoundError if there is no such user.
  [[nodiscard]] UserRead get(std::string_view user) const;

  /// Creates a user, with the role assignments that it has, and returns the user as the API stored
  /// it.
  ///
  /// A wait is for the user. A role can reach the PDP later, such as one on a resource instance. To
  /// wait for a role, use assign_role().
  ///
  /// Throws ConflictError if there is already a user with this key, or if a role assignment names a
  /// resource instance that is in another tenant. Throws NotFoundError if a role assignment names a
  /// role, a tenant or a resource that does not exist.
  UserRead create(const UserCreate& user) const;

  /// Changes a user, and returns the user after the change. Fields that are not set stay as they
  /// are, `nullptr` clears a field, and new attributes replace all old ones.
  ///
  /// Throws NotFoundError if there is no such user.
  UserRead update(std::string_view user, const UserUpdate& changes) const;

  /// Creates a user, or updates the one with the same key. Use this when a user logs in, for
  /// example.
  ///
  ///     permit::UserCreate alice("alice");
  ///     alice.email = "alice@example.com";
  ///     const permit::UserSyncResult result = client.users().sync(alice);
  ///     std::cout << result.user.key << (result.created ? " is new\n" : "\n");
  ///
  /// Fields of an existing user that are not set stay as they are, and new attributes replace all
  /// old ones. The role assignments are added to those that the user has. This never removes a
  /// role: unassign_role() does.
  ///
  /// A wait is for the user. A role can reach the PDP later, such as one on a resource instance. To
  /// wait for a role, use assign_role().
  ///
  /// Throws ConflictError if a role assignment names a resource instance that is in another tenant.
  /// Throws NotFoundError if a role assignment names a role, a tenant or a resource that does not
  /// exist.
  UserSyncResult sync(const UserCreate& user) const;

  /// Deletes a user with everything that belongs to it, such as its role assignments.
  ///
  /// Throws NotFoundError if there is no such user, unless an earlier attempt of this call may have
  /// deleted it.
  void remove(std::string_view user) const;

  /// Assigns a role to a user, and returns the assignment as the API stored it, or the one that
  /// exists already.
  ///
  ///     permit::UserRoleCreate viewer("viewer");
  ///     viewer.tenant = "acme";
  ///     client.users().assign_role("alice", viewer);
  ///
  /// It needs a tenant, a resource instance or both. With both, a resource instance that does not
  /// exist is created in the tenant, unless it is given by its ID.
  ///
  /// Throws ConflictError if the resource instance is in another tenant, or if another call for the
  /// same assignment runs at the same moment. Throws NotFoundError if there is no such user, role,
  /// tenant or resource instance.
  RoleAssignmentRead assign_role(std::string_view user, const UserRoleCreate& role) const;

  /// Removes a role from a user.
  ///
  /// Throws NotFoundError if the user does not have this role there, also if an earlier attempt of
  /// this call may have removed it.
  void unassign_role(std::string_view user, const UserRoleRemove& role) const;

  /// Returns the role assignments of a user, with those on resource instances, or none if there is
  /// no such user. Only a loop over them sends requests.
  ///
  /// With `tenant`, they are those in one tenant, by its key or ID. With `std::nullopt`, they are
  /// those in all tenants.
  ///
  /// It always asks the API, also with ClientOptions::facts_via_pdp. RoleAssignmentsService::all
  /// reads them through the PDP.
  ///
  /// Throws std::invalid_argument if the user or the tenant is blank.
  [[nodiscard]] Paged<RoleAssignmentRead> get_assigned_roles(
      std::string_view user, std::optional<std::string_view> tenant = std::nullopt) const;

  /// Creates users, at least one, as create() does. If the call fails with an error of the API, for
  /// example because one user exists already, it creates none of them.
  ///
  /// The API limits how many users one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// Throws ConflictError if there is already a user with one of the keys, or if a role assignment
  /// names a resource instance that is in another tenant. Throws ForbiddenError if there are more
  /// users than the API allows in one call, or if the API key may not create users. Throws
  /// NotFoundError if a role assignment names a role, a tenant or a resource that does not exist.
  void bulk_create(const std::vector<UserCreate>& users) const;

  /// Creates each user that does not exist, and updates each one that does, as sync() does. It
  /// takes at least one user, and each key once.
  ///
  /// Fields that are not set stay as they are, and no role is removed. If the call fails with an
  /// error of the API, it changes nothing.
  ///
  /// The API limits how many users one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// Throws ConflictError if a role assignment names a resource instance that is in another tenant.
  /// Throws ForbiddenError if there are more users or role assignments than the API allows in one
  /// call, or if the API key may not update users. Throws NotFoundError if a role assignment names
  /// a role, a tenant or a resource that does not exist.
  void bulk_replace(const std::vector<UserCreate>& users) const;

  /// Deletes users with everything that belongs to them, such as their role assignments. It takes
  /// their keys or IDs, at least one. Users that do not exist are skipped, and the API does not say
  /// which or how many those were.
  ///
  /// The API limits how many users one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// Throws ForbiddenError if there are more users than the API allows in one call, or if the API
  /// key may not delete users.
  void bulk_delete(const std::vector<std::string>& users) const;

  /// Returns a copy of the service whose create(), update(), sync(), assign_role() and
  /// unassign_role() wait until the PDP container has the change. The time limit of a call is
  /// longer by this wait. What `wait` does not say about the time after it comes from
  /// ClientOptions::wait_for_sync.
  ///
  /// Every other method of the copy throws std::logic_error, except get_assigned_roles(), which
  /// does not use the PDP. So does this call, if ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] UsersService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit UsersService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USERS_H
