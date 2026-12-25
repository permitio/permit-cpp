#include <permit/services/role_assignments.h>

#include <optional>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

RoleAssignmentsService role_assignments(const Handle& handle) {
  return handle.waiting(handle.client().role_assignments());
}

RoleAssignmentListOptions list_options(Arguments& args) {
  RoleAssignmentListOptions options;
  args.paging(options);
  args.query("user", options.users);
  args.query("role", options.roles);
  args.query("tenant", options.tenants);
  args.query("resource", options.resource);
  args.query("resource_instance", options.resource_instance);
  args.query("include_total_count", options.include_total_count);
  return options;
}

}  // namespace

void add_role_assignments(Calls& calls) {
  calls.add_list(
      "roleAssignments.list",
      [](const Handle& handle, Arguments& args) {
        return role_assignments(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return role_assignments(handle).all(list_options(args));
      });
  calls.add_list(
      "roleAssignments.listDetailed",
      [](const Handle& handle, Arguments& args) {
        return role_assignments(handle).list_detailed(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return role_assignments(handle).all_detailed(list_options(args));
      });
  calls.add("roleAssignments.assign", [](const Handle& handle, Arguments& args) {
    return role_assignments(handle).assign(args.body<RoleAssignmentCreate>());
  });
  calls.add("roleAssignments.unassign", [](const Handle& handle, Arguments& args) {
    role_assignments(handle).unassign(args.body<RoleAssignmentRemove>());
  });
  // Without a policy in the case, it is the default of the SDK that has to be right.
  calls.add("roleAssignments.bulkAssign", [](const Handle& handle, Arguments& args) {
    const auto assignments = args.body<std::vector<RoleAssignmentCreate>>();
    std::optional<MissingUserPolicy> missing_users;
    args.query("missing_user_policy", missing_users);
    const RoleAssignmentsService service = role_assignments(handle);
    return missing_users ? service.bulk_assign(assignments, *missing_users)
                         : service.bulk_assign(assignments);
  });
  calls.add("roleAssignments.bulkUnassign", [](const Handle& handle, Arguments& args) {
    return role_assignments(handle).bulk_unassign(args.body<std::vector<RoleAssignmentRemove>>());
  });
}

}  // namespace permit::test
