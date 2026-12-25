#include <permit/services/role_assignments.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "services/assigning.h"

namespace permit {
namespace {

using detail::Call;
using detail::Caller;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

/// Makes the call of a list, with the filters that all of them have.
Call list_call(const Route& route, const RoleAssignmentListOptions& options) {
  Call call = Call::fact(route);
  call.query.add_key("resource", options.resource)
      .add_key("resource_instance", options.resource_instance)
      .add_keys("role", options.roles)
      .add_keys("tenant", options.tenants)
      .add_keys("user", options.users);
  return call;
}

}  // namespace

Page<RoleAssignmentRead> RoleAssignmentsService::list(
    const RoleAssignmentListOptions& options) const {
  api_->require_open();
  Call call = list_call(routes::list_role_assignments, options);
  call.query.add_flag("include_total_count", options.include_total_count);
  return api_->list<RoleAssignmentRead>(std::move(call), detail::paging(options));
}

Paged<RoleAssignmentRead> RoleAssignmentsService::all(
    const RoleAssignmentListOptions& options) const {
  api_->require_open();
  return api_->all<RoleAssignmentRead>(list_call(routes::list_role_assignments, options),
                                       detail::paging(options),
                                       Caller::max_per_page_of_role_assignments);
}

Page<RoleAssignmentDetailedRead> RoleAssignmentsService::list_detailed(
    const RoleAssignmentListOptions& options) const {
  api_->require_open();
  return api_->list<RoleAssignmentDetailedRead>(
      list_call(routes::list_role_assignments_detailed, options), detail::paging(options));
}

Paged<RoleAssignmentDetailedRead> RoleAssignmentsService::all_detailed(
    const RoleAssignmentListOptions& options) const {
  api_->require_open();
  return api_->all<RoleAssignmentDetailedRead>(
      list_call(routes::list_role_assignments_detailed, options), detail::paging(options),
      Caller::max_per_page_of_role_assignments);
}

RoleAssignmentRead RoleAssignmentsService::assign(const RoleAssignmentCreate& assignment) const {
  api_->require_open();
  return api_->read<RoleAssignmentRead>(detail::assigning(routes::assign_role, assignment));
}

void RoleAssignmentsService::unassign(const RoleAssignmentRemove& assignment) const {
  api_->require_open();
  Call call = Call::fact(routes::unassign_role);
  call.body = Codec<RoleAssignmentRemove>::write(assignment);
  api_->run(call);
}

BulkRoleAssignmentReport RoleAssignmentsService::bulk_assign(
    const std::vector<RoleAssignmentCreate>& assignments,
    const MissingUserPolicy& missing_users) const {
  api_->require_open();
  Call call = Call::fact(routes::bulk_assign_role);
  call.query.add("missing_user_policy", missing_users.value());
  call.body = Codec<std::vector<RoleAssignmentCreate>>::write(assignments);
  return api_->read<BulkRoleAssignmentReport>(call);
}

BulkRoleUnassignmentReport RoleAssignmentsService::bulk_unassign(
    const std::vector<RoleAssignmentRemove>& assignments) const {
  api_->require_open();
  Call call = Call::fact(routes::bulk_unassign_role);
  call.body = Codec<std::vector<RoleAssignmentRemove>>::write(assignments);
  return api_->read<BulkRoleUnassignmentReport>(call);
}

RoleAssignmentsService RoleAssignmentsService::wait_for_sync(const SyncWait& wait) const {
  return RoleAssignmentsService(api_->with_wait(wait));
}

}  // namespace permit
