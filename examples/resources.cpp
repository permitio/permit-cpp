// Gets the service `resources` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resources.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourcesService resources = client.resources();
    static_cast<void>(resources);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
