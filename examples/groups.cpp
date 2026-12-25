// Creates a group whose members can review one document. It needs PERMIT_API_KEY, and an
// environment with the user `bob`, the role `reviewer` of the resource `document`, and the document
// `report-7` in the tenant `default`, but without a group `support`: the example creates this
// group, and deletes it at the end. The resource type `group`, which the API creates with the first
// group, stays.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/groups.h>

int main() {
  try {
    const permit::Client client;
    const permit::GroupsService groups = client.groups();
    groups.create(permit::GroupCreate("support", "default"));

    // The members of the group get its role on the document.
    const permit::GroupAddRole reviewer("reviewer", "report-7", "document", "default");
    groups.assign_role_to_group("support", reviewer);
    groups.assign_user_to_group("bob", "support", permit::GroupAssignUser("default"));
    for (const permit::GroupUserRead& member : groups.all_users("support")) {
      std::cout << member.key << " can review report-7\n";
    }

    permit::GroupListOptions options;
    options.tenant = "default";
    for (const permit::GroupRead& group : groups.all(options)) {
      std::cout << group.group_instance_key << " in " << group.group_tenant << '\n';
    }

    // The members lose the roles that they had through the group.
    groups.remove("support");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
