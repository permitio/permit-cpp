// Gets the service `groups` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/groups.h>

int main() {
  try {
    const permit::Client client;
    const permit::GroupsService groups = client.groups();
    static_cast<void>(groups);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
