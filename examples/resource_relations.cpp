// Gets the service `resource_relations` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_relations.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceRelationsService resource_relations = client.resource_relations();
    static_cast<void>(resource_relations);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
