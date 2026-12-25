// Gets the service `resource_actions` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_actions.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceActionsService resource_actions = client.resource_actions();
    static_cast<void>(resource_actions);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
