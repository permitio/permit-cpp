// Gets the service `api_keys` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/api_keys.h>

int main() {
  try {
    const permit::Client client;
    const permit::ApiKeysService api_keys = client.api_keys();
    static_cast<void>(api_keys);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
