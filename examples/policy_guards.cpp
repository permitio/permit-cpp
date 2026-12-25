// Gets the service `policy_guards` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/policy_guards.h>

int main() {
  try {
    const permit::Client client;
    const permit::PolicyGuardsService policy_guards = client.policy_guards();
    static_cast<void>(policy_guards);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
