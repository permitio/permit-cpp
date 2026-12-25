// Gets the service `resource_attributes` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_attributes.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceAttributesService resource_attributes = client.resource_attributes();
    static_cast<void>(resource_attributes);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
