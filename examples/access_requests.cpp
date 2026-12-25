// Gets the service `access_requests` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/access_requests.h>

int main() {
  try {
    const permit::Client client;
    const permit::AccessRequestsService access_requests = client.access_requests();
    static_cast<void>(access_requests);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
