// Gets the service `users` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::UsersService users = client.users();
    static_cast<void>(users);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
