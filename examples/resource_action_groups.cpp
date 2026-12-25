// Gets the service `resource_action_groups` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_action_groups.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceActionGroupsService resource_action_groups =
        client.resource_action_groups();
    static_cast<void>(resource_action_groups);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
