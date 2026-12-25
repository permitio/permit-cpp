// Gets the service `environments` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/environments.h>

int main() {
  try {
    const permit::Client client;
    const permit::EnvironmentsService environments = client.environments();
    static_cast<void>(environments);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
