// Gets the service `elements_configs` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/elements_configs.h>

int main() {
  try {
    const permit::Client client;
    const permit::ElementsConfigsService elements_configs = client.elements_configs();
    static_cast<void>(elements_configs);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
