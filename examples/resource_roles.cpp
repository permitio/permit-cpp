// Gets the service `resource_roles` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_roles.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceRolesService resource_roles = client.resource_roles();
    static_cast<void>(resource_roles);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
