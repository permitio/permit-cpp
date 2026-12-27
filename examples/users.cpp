// Saves a user when they log in, and gives them a role in a tenant. It needs PERMIT_API_KEY, and an
// environment with the tenant `default` and the role `viewer`, but without a real user `carol`: the
// example changes this user, and deletes it if it created it.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::UsersService users = client.users();

    // Creates the user, or updates the one with this key.
    permit::UserCreate carol("carol");
    carol.email = "carol@example.com";
    carol.attributes = {{"team", "sales"}};
    const permit::UserSyncResult saved = users.sync(carol);
    std::cout << (saved.created ? "carol is new\n" : "carol is back\n");

    // The same assignment a second time changes nothing.
    permit::UserRoleCreate viewer("viewer");
    viewer.tenant = "default";
    users.assign_role("carol", viewer);
    for (const permit::RoleAssignmentRead& held : users.get_assigned_roles("carol")) {
      std::cout << held.role << " in " << held.tenant.value_or("no tenant") << '\n';
    }

    // Fields that are not set stay as they are, and nullptr clears one.
    permit::UserUpdate changes;
    changes.first_name = "Carol";
    changes.email = nullptr;
    users.update("carol", changes);

    // This removes the roles of the user too.
    if (saved.created) users.remove("carol");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
