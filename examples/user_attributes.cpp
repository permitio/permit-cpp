// Gets the service `user_attributes` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/user_attributes.h>

int main() {
  try {
    const permit::Client client;
    const permit::UserAttributesService user_attributes = client.user_attributes();
    static_cast<void>(user_attributes);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
