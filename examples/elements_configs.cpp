// Creates the configuration of an Element that manages users, for admins. It needs PERMIT_API_KEY,
// and an environment with the role `admin`, but without a configuration `members`: the example
// deletes the one that it created. The configurations of Elements are early access.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/elements_configs.h>

int main() {
  try {
    const permit::Client client;
    const permit::ElementsConfigsService configs = client.elements_configs();

    const permit::JsonObject settings;
    configs.create(permit::ElementsConfigCreate("members", "Members",
                                                permit::ElementsType::user_management, settings,
                                                {{"LEVEL_1", {"admin"}}}));

    const permit::ElementsConfigRead members = configs.get("members");
    std::cout << members.name << " is a " << members.elements_type << '\n';
    for (const auto& [level, roles] : members.roles_to_levels) {
      for (const permit::PermissionLevelRoleRead& role : roles) {
        std::cout << role.key << " has " << level << '\n';
      }
    }

    configs.remove("members");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
