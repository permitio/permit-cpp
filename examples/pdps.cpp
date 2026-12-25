// Gets the service `pdps` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/pdps.h>

int main() {
  try {
    const permit::Client client;
    const permit::PdpsService pdps = client.pdps();
    static_cast<void>(pdps);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
