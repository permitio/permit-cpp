// Gets the service `elements` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/elements.h>

int main() {
  try {
    const permit::Client client;
    const permit::ElementsService elements = client.elements();
    static_cast<void>(elements);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
