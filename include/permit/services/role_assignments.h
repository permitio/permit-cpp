#ifndef PERMIT_SERVICES_ROLE_ASSIGNMENTS_H
#define PERMIT_SERVICES_ROLE_ASSIGNMENTS_H

#include <memory>
#include <optional>
#include <string>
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

/// The page and the filters of the lists of RoleAssignmentsService. An assignment has to match
/// every filter that is set. A blank filter throws std::invalid_argument.
struct RoleAssignmentListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of assignments on a page, at most 1000. If it is not set, `list` and
  /// `list_detailed` read 30, and `all` and `all_detailed` read pages of 1000.
  std::optional<int> per_page{};
  /// Lists only the assignments of these users, by up to 100 keys or IDs. An empty list throws.
  /// `std::nullopt` and `{}` do not filter.
  std::optional<std::vector<std::string>> users{};
  /// Lists only the assignments of these roles, by up to 100 keys or IDs. An empty list throws.
  /// `std::nullopt` and `{}` do not filter.
  std::optional<std::vector<std::string>> roles{};
  /// Lists only the assignments in these tenants, by up to 100 keys or IDs. An empty list throws.
  /// `std::nullopt` and `{}` do not filter.
  std::optional<std::vector<std::string>> tenants{};
  /// Lists only the assignments on the instances of this resource, by its key, such as `document`,
  /// or its ID.
  std::optional<std::string> resource{};
  /// Lists only the assignments on this resource instance, such as `document:doc-1`, or by its ID.
  /// Set at most one tenant with it, because the API looks for the instance only in the last one.
  std::optional<std::string> resource_instance{};
  /// Whether `list` asks for Page::total_count, which is not set without this. `list_detailed`
  /// always gives it. The API marks its parameter for this as deprecated.
  bool include_total_count = false;
};

/// The role assignments of an environment. An assignment gives a user a role in a tenant, or on one
/// resource instance.
///
/// The first role in a tenant also makes the user a member of the tenant, and removing the last one
/// ends the membership.
class RoleAssignmentsService {
 public:
  /// Returns one page of the role assignments. `options` has the page and the filters, such as
  /// RoleAssignmentListOptions::users.
  ///
  /// Throws NotFoundError if there is no such resource or resource instance to filter by.
  [[nodiscard]] Page<RoleAssignmentRead> list(const RoleAssignmentListOptions& options = {}) const;
  /// Returns all role assignments that match, from the page of the options on. Only a loop over
  /// them sends requests.
  [[nodiscard]] Paged<RoleAssignmentRead> all(const RoleAssignmentListOptions& options = {}) const;

  /// Returns one page of the role assignments, with the details of the user, the role, the tenant
  /// and the resource instance of each. `options` has the page and the filters, as in list().
  ///
  /// Throws NotFoundError if there is no such resource or resource instance to filter by.
  [[nodiscard]] Page<RoleAssignmentDetailedRead> list_detailed(
      const RoleAssignmentListOptions& options = {}) const;
  /// Returns all role assignments that match, with their details, from the page of the options on.
  /// Only a loop over them sends requests.
  ///
  /// The API leaves an assignment out of its page if the user or the role no longer exists. A page
  /// that has only such assignments is empty and ends the loop, although others can follow. This is
  /// most likely with small pages, so keep the default of 1000, or use all(), which has these
  /// assignments too.
  [[nodiscard]] Paged<RoleAssignmentDetailedRead> all_detailed(
      const RoleAssignmentListOptions& options = {}) const;

  /// Assigns a role to a user, and returns the assignment as the API stored it, or the one that
  /// exists already.
  ///
  /// It needs a tenant, a resource instance or both. With both, a resource instance that does not
  /// exist is created in the tenant, unless it is given by its ID.
  ///
  /// Throws ConflictError if the resource instance is in another tenant, or if another call for the
  /// same assignment runs at the same moment. Throws NotFoundError if there is no such user, role,
  /// tenant or resource instance.
  RoleAssignmentRead assign(const RoleAssignmentCreate& assignment) const;

  /// Removes a role from a user. `assignment` names the user, the role, the tenant, and the
  /// resource instance for a role on one.
  ///
  /// Throws NotFoundError if the user does not have this role there, also if an earlier attempt of
  /// this call may have removed it.
  void unassign(const RoleAssignmentRemove& assignment) const;

  /// Makes assignments, at least one, as assign() does, and returns how many of them are new. If
  /// the call fails with an error of the API, it assigns nothing.
  ///
  /// An assignment on a resource instance that does not exist needs the key of a tenant, because
  /// the API does not take an ID here.
  ///
  /// The API limits how many assignments one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// `missing_users` says what happens to an assignment whose user does not exist: the call fails,
  /// skips the assignment or creates the user. With MissingUserPolicy::ignore, the call succeeds
  /// even if it skips assignments. Compare the count in the report with the number of assignments.
  /// The report does not say which ones were skipped, and does not tell them from those that
  /// existed already. The API still creates the resource instances of skipped assignments, if they
  /// do not exist.
  ///
  /// The client sends the request again after a server error or a lost reply. The count is that of
  /// the last request, and leaves out what an earlier one assigned.
  ///
  /// Throws ConflictError if a resource instance is in another tenant. Throws ForbiddenError if
  /// there are more assignments than the API allows in one call, or if the API key may not assign
  /// roles. Throws NotFoundError if there is no such role or tenant, no resource instance with the
  /// given ID, or no such user with MissingUserPolicy::fail.
  BulkRoleAssignmentReport bulk_assign(
      const std::vector<RoleAssignmentCreate>& assignments,
      const MissingUserPolicy& missing_users = MissingUserPolicy::fail) const;

  /// Removes assignments, at least one, and returns how many were removed. Assignments that do not
  /// exist are skipped, and the call still succeeds. Compare the count in the report with the
  /// number of assignments. The report does not say which ones were skipped.
  ///
  /// The API limits how many assignments one call takes, see
  /// https://docs.permit.io/how-to/bulk-operations#bulk-limits.
  ///
  /// An assignment on a resource instance is skipped only if the instance exists. If the tenant of
  /// one assignment does not have the instance, for example because it was deleted, the call throws
  /// NotFoundError and removes none of the roles. Deleting an instance also removes the roles on
  /// it, so leave out assignments on deleted instances.
  ///
  /// The client sends the request again after a server error or a lost reply. The report then does
  /// not count what an earlier request removed.
  ///
  /// Throws ForbiddenError if there are more assignments than the API allows in one call, or if the
  /// API key may not remove roles.
  BulkRoleUnassignmentReport bulk_unassign(
      const std::vector<RoleAssignmentRemove>& assignments) const;

  /// Returns a copy of the service whose assign() and unassign() wait until the PDP container has
  /// the change. The time limit of a call is longer by this wait. What `wait` does not say about
  /// the time after it comes from ClientOptions::wait_for_sync.
  ///
  /// Every other method of the copy throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] RoleAssignmentsService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit RoleAssignmentsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ROLE_ASSIGNMENTS_H
