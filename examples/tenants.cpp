// Gets the service `tenants` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/tenants.h>

int main() {
  try {
    const permit::Client client;
    const permit::TenantsService tenants = client.tenants();
    static_cast<void>(tenants);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
