#ifndef PERMIT_SERVICES_TENANTS_H
#define PERMIT_SERVICES_TENANTS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/client_options.h>
#include <permit/json.h>
#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of TenantsService::list and TenantsService::all. A filter that is not
/// set, which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct TenantListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of tenants on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only tenants whose name or key has this text.
  std::optional<std::string> search{};
  /// Lists only tenants that have each of these values in their attributes, such as
  /// `{{"tier", "gold"}}`. An empty map does not filter.
  ///
  /// The API compares the text of the values, with the same case. So `true` also finds the text
  /// `"true"`, and `10` does not find a value that was saved as `10.0`. A list, an object, null and
  /// a blank name throw std::invalid_argument.
  JsonObject attributes{};
  /// Whether `list` asks for Page::total_count, which is not set without this. The API marks its
  /// parameter for this as deprecated.
  bool include_total_count = false;
};

/// The page and the filters of TenantsService::list_tenant_users and
/// TenantsService::all_tenant_users. A filter that is not set, which is `std::nullopt`, does not
/// filter. A blank one throws std::invalid_argument, except for `role`.
struct TenantUserListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of users on a page, at most 100. If it is not set, `list_tenant_users` reads 30,
  /// and `all_tenant_users` reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only users whose key, email, first name or last name has this text.
  std::optional<std::string> search{};
  /// Lists only users who have this role in the tenant, by the key or the ID of the role. A role on
  /// a resource instance does not count.
  ///
  /// An empty text lists the users of the tenant who have no role at all, also none in another
  /// tenant or on a resource instance.
  std::optional<std::string> role{};
  /// Whether UserInTenant::resource_instance_roles of each user has the roles on resource
  /// instances. Without it, that list is empty.
  bool include_resource_instance_roles = false;
};

/// The tenants of an environment, and the users that belong to them.
///
/// A method that acts on one tenant or one user takes its key or ID. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class TenantsService {
 public:
  /// Returns one page of the tenants. `options` has the page and the filters, such as
  /// TenantListOptions::search.
  [[nodiscard]] Page<TenantRead> list(const TenantListOptions& options = {}) const;
  /// Returns all tenants that match, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<TenantRead> all(const TenantListOptions& options = {}) const;

  /// Returns a tenant. Throws NotFoundError if there is no such tenant.
  [[nodiscard]] TenantRead get(std::string_view tenant) const;

  /// Creates a tenant, and returns it as the API stored it.
  ///
  /// Throws ConflictError if there is already a tenant with this key, even an identical one.
  TenantRead create(const TenantCreate& tenant) const;

  /// Changes a tenant, and returns the tenant after the change. Fields that are not set stay as
  /// they are, `nullptr` clears a field, and new attributes replace all old ones.
  ///
  /// Throws NotFoundError if there is no such tenant.
  TenantRead update(std::string_view tenant, const TenantUpdate& changes) const;

  /// Deletes a tenant with all data that belongs to it.
  ///
  /// Throws NotFoundError if there is no such tenant, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view tenant) const;

  /// Returns one page of the users of a tenant. It has no users if there is no such tenant.
  /// `options` has the page and the filters, such as TenantUserListOptions::role.
  [[nodiscard]] Page<UserRead> list_tenant_users(std::string_view tenant,
                                                 const TenantUserListOptions& options = {}) const;
  /// Returns all users of a tenant that match, from the page of the options on, or none if there is
  /// no such tenant. Only a loop over them sends requests, and it throws for a text that cannot be
  /// a tenant.
  [[nodiscard]] Paged<UserRead> all_tenant_users(std::string_view tenant,
                                                 const TenantUserListOptions& options = {}) const;

  /// Creates a user, adds it to a tenant, and returns the user as the API stored it. A role
  /// assignment of the user applies in the tenant that it names, which can be another one, and adds
  /// the user to that tenant too.
  ///
  /// To add a user that exists already, assign it a role in the tenant with
  /// UsersService::assign_role.
  ///
  /// Throws ConflictError if the environment already has a user with this key, in this tenant or
  /// not, or if a role assignment names a resource instance that is in another tenant. Throws
  /// NotFoundError if there is no such tenant, or if a role assignment names a role, a tenant or a
  /// resource that does not exist.
  UserRead add_user(std::string_view tenant, const UserCreate& user) const;

  /// Removes a user from a tenant, with the roles that the user has in it, also on its resource
  /// instances. A user who then has no role or membership in any tenant is deleted from the
  /// environment.
  ///
  /// Throws NotFoundError if the user has neither a role nor a membership in the tenant, unless an
  /// earlier attempt of this call may have removed them.
  void remove_user(std::string_view tenant, std::string_view user) const;

  /// Creates tenants, at least one. If the call fails with an error of the API, for example because
  /// one tenant exists already, it creates none of them.
  ///
  /// The API limits how many tenants one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// Throws ConflictError if there is already a tenant with one of the keys. Throws ForbiddenError
  /// if there are more tenants than the API allows in one call, or if the API key may not create
  /// tenants.
  void bulk_create(const std::vector<TenantCreate>& tenants) const;

  /// Deletes tenants with all data that belongs to them. It takes their keys or IDs, at least one,
  /// and each tenant once. If one of them does not exist, the call fails and deletes none, unlike
  /// UsersService::bulk_delete.
  ///
  /// The API limits how many tenants one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// The client sends the request again after a server error or a lost reply. The call can then
  /// throw NotFoundError although an earlier request deleted the tenants.
  ///
  /// Throws ForbiddenError if there are more tenants than the API allows in one call, or if the API
  /// key may not delete tenants. Throws NotFoundError if one of the tenants does not exist.
  void bulk_delete(const std::vector<std::string>& tenants) const;

  /// Returns a copy of the service whose create() waits until the PDP container has the tenant. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after it
  /// comes from ClientOptions::wait_for_sync.
  ///
  /// Every other method of the copy throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] TenantsService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit TenantsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_TENANTS_H
