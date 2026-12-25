// Gets the service `roles` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/roles.h>

int main() {
  try {
    const permit::Client client;
    const permit::RolesService roles = client.roles();
    static_cast<void>(roles);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
