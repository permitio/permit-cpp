// Gets the service `relationship_tuples` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/relationship_tuples.h>

int main() {
  try {
    const permit::Client client;
    const permit::RelationshipTuplesService relationship_tuples = client.relationship_tuples();
    static_cast<void>(relationship_tuples);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
