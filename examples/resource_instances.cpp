// Gets the service `resource_instances` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_instances.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceInstancesService resource_instances = client.resource_instances();
    static_cast<void>(resource_instances);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
