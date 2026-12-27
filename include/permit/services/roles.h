#ifndef PERMIT_SERVICES_ROLES_H
#define PERMIT_SERVICES_ROLES_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/json.h>
#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of RolesService::list and RolesService::all. A filter that is not set,
/// which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct RoleListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of roles on a page, at most 100. If it is not set, `list` reads 30, and `all` reads
  /// pages of 100.
  std::optional<int> per_page{};
  /// Lists only roles whose name or key has this text.
  std::optional<std::string> search{};
  /// Lists only roles that have all of these values in their attributes, such as `gold` for `tier`.
  /// A value is a text, a number, true or false. An empty map does not filter.
  ///
  /// The API compares the text of the values, with the same case. So `true` also finds the text
  /// `"true"`, and `10` does not find a value that was saved as `10.0`.
  ///
  /// The call throws std::invalid_argument for a blank name, and for a value that is a list, an
  /// object or null.
  JsonObject attributes{};
  /// Whether to ask for Page::total_count, which is not set without this. The API marks its
  /// parameter for this as deprecated.
  bool include_total_count = false;
};

/// The tenant roles of an environment. A user has such a role in a tenant, and it can grant
/// permissions on every resource. For the roles of one resource, see ResourceRolesService::create.
///
/// A method that acts on one role takes the key or the ID of the role. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class RolesService {
 public:
  /// Returns one page of the roles. `options` has the page and the filters, such as
  /// RoleListOptions::search.
  [[nodiscard]] Page<RoleRead> list(const RoleListOptions& options = {}) const;
  /// Returns all roles that match, from the page of the options on. Only a loop over them sends
  /// requests.
  ///
  /// The API sorts them by the time of creation, which is the same for all roles of one
  /// bulk_replace(). If these fill more than one page, a loop can miss a role or give it twice,
  /// also when nothing changes. Before you act on a role that is missing, ask for it with get().
  [[nodiscard]] Paged<RoleRead> all(const RoleListOptions& options = {}) const;

  /// Returns a role. Throws NotFoundError if there is no such role.
  [[nodiscard]] RoleRead get(std::string_view role) const;

  /// Creates a role, and returns the role as the API stored it.
  ///
  /// Throws ConflictError if there is already a tenant role, a user set or a resource with this
  /// key. Throws NotFoundError if the role names a permission or a role that does not exist.
  RoleRead create(const RoleCreate& role) const;

  /// Changes a role, and returns the role after the change. Fields that are not set stay as they
  /// are, `nullptr` clears a field, and each field that is set replaces the whole old value, except
  /// for RoleUpdate::granted_to, see DerivedRoleBlockEdit. To add or remove single permissions, use
  /// assign_permissions() and remove_permissions().
  ///
  /// Throws NotFoundError if there is no such role, or if the update names a permission or a role
  /// that does not exist.
  RoleRead update(std::string_view role, const RoleUpdate& changes) const;

  /// Deletes a role with everything that belongs to it: its permissions, its assignments to users
  /// and its condition set rules. The roles that extend it stay, without the permissions that they
  /// had from it.
  ///
  /// Throws NotFoundError if there is no such role, unless an earlier attempt of this call may have
  /// deleted it.
  void remove(std::string_view role) const;

  /// Returns the roles that a role extends, those that they extend, and so on. Throws NotFoundError
  /// if there is no such role.
  [[nodiscard]] std::vector<RoleRead> ancestors(std::string_view role) const;

  /// Returns the roles that extend a role, those that extend them, and so on. Throws NotFoundError
  /// if there is no such role.
  [[nodiscard]] std::vector<RoleRead> descendants(std::string_view role) const;

  /// Adds permissions to a role, which keeps those that it has, and returns the role after the
  /// change. Each permission is an action or an action group with its resource, such as
  /// `document:read`.
  ///
  /// Throws NotFoundError if there is no such role or permission.
  RoleRead assign_permissions(std::string_view role,
                              const std::vector<std::string>& permissions) const;

  /// Removes permissions from a role, and returns the role after the change. Each permission is an
  /// action or an action group with its resource, such as `document:read`. Permissions that the
  /// role does not have are skipped.
  ///
  /// Throws NotFoundError if there is no such role.
  RoleRead remove_permissions(std::string_view role,
                              const std::vector<std::string>& permissions) const;

  /// Creates each role that does not exist, and replaces each one that does. It takes at least one
  /// role, and each role once. They can be tenant roles and roles of resources. Other roles stay as
  /// they are. If the call fails with an error of the API, it changes nothing.
  ///
  /// The API limits how many roles one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// This is not an update(). A role that exists loses its description, its attributes and its
  /// permissions for single actions if the new definition leaves them out. It keeps the roles that
  /// it extends, its derivations and its action groups. To change the settings of a derivation that
  /// the role already has, use an update of the role and not this call, as DerivedRoleBlockEdit
  /// says.
  ///
  /// Returns the keys of the roles that the call created and of those that it replaced, in no
  /// particular order. The key of a role of a resource has the form `document#editor`. The client
  /// sends the request again after a server error or a lost reply. The roles that an earlier
  /// request created are then in RoleCreateBulkOperationResult::updated, and not in
  /// RoleCreateBulkOperationResult::created.
  ///
  /// Throws NotFoundError if a role names a resource, an action or a role that does not exist.
  RoleCreateBulkOperationResult bulk_replace(const std::vector<RoleCreateBulk>& roles) const;

 private:
  friend class Client;
  explicit RolesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ROLES_H
