// Groups two actions of a resource, so that one permission can stand for both. It needs
// PERMIT_API_KEY, and an environment with the resource `document` and its actions `read` and
// `write`, but without an action group `manage`: the example creates this group and deletes it at
// the end.

#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <permit/client.h>
#include <permit/services/resource_action_groups.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceActionGroupsService groups = client.resource_action_groups();

    // A role with the permission `document:manage` may do every action of the group.
    permit::ResourceActionGroupCreate manage("manage", "Manage");
    manage.actions = std::vector<std::string>{"read", "write"};
    groups.create("document", manage);

    for (const permit::ResourceActionGroupRead& group : groups.all("document")) {
      std::cout << group.key << " stands for:\n";
      for (const std::string& action : group.actions) std::cout << "  " << action << '\n';
    }

    // The new list replaces the old one, so users with this permission can only read now.
    permit::ResourceActionGroupUpdate changes;
    changes.actions = std::vector<std::string>{"read"};
    groups.update("document", "manage", changes);

    groups.remove("document", "manage");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
