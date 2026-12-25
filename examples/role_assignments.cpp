// Gives two users a role in a tenant with one call, lists who has the role, and takes it away from
// one of them. It needs PERMIT_API_KEY, and an environment with the tenant `default` and the role
// `viewer`, but without real users `erin` and `frank`: the example creates both, and deletes them.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/role_assignments.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::RoleAssignmentsService assignments = client.role_assignments();

    // Creates the users that do not exist. Without the policy, the call would fail.
    permit::RoleAssignmentCreate erin("viewer", "erin");
    erin.tenant = "default";
    permit::RoleAssignmentCreate frank("viewer", "frank");
    frank.tenant = "default";
    const permit::BulkRoleAssignmentReport report =
        assignments.bulk_assign({erin, frank}, permit::MissingUserPolicy::create);
    std::cout << report.assignments_created << " new assignments\n";

    // An assignment has to match every filter.
    permit::RoleAssignmentListOptions viewers;
    viewers.roles = {"viewer"};
    viewers.tenants = {"default"};
    for (const permit::RoleAssignmentRead& held : assignments.all(viewers)) {
      std::cout << held.user << " is a viewer\n";
    }

    assignments.unassign(permit::RoleAssignmentRemove("viewer", "erin", "default"));

    // This removes the role of the other user too.
    client.users().bulk_delete({"erin", "frank"});
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
