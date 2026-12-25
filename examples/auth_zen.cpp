// Gets the service `auth_zen` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/auth_zen.h>

int main() {
  try {
    const permit::Client client;
    const permit::AuthZenService auth_zen = client.auth_zen();
    static_cast<void>(auth_zen);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
