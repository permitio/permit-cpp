// Creates a role that may read documents, lets it read folders too, and deletes it. It needs
// PERMIT_API_KEY, and an environment with the resources `document` and `folder`, which have the
// action `read`. If the environment has a role `auditor` already, the example fails and changes
// nothing.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/roles.h>

int main() {
  try {
    const permit::Client client;
    const permit::RolesService roles = client.roles();

    // A permission of a tenant role is an action with its resource.
    permit::RoleCreate auditor("auditor", "Auditor");
    auditor.description = "Reads everything, and changes nothing";
    auditor.permissions = {"document:read"};
    std::cout << "Created the role " << roles.create(auditor).key << '\n';

    // This adds to the permissions. An update would replace them.
    const permit::RoleRead changed = roles.assign_permissions("auditor", {"folder:read"});
    if (changed.permissions) {
      std::cout << "It has " << changed.permissions->size() << " permissions\n";
    }

    permit::RoleListOptions options;
    options.search = "audit";
    for (const permit::RoleRead& role : roles.all(options)) {
      std::cout << "Found " << role.key << " (" << role.name << ")\n";
    }

    // Users who have the role lose it.
    roles.remove("auditor");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
