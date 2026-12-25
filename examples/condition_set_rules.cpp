// Gets the service `condition_set_rules` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/condition_set_rules.h>

int main() {
  try {
    const permit::Client client;
    const permit::ConditionSetRulesService condition_set_rules = client.condition_set_rules();
    static_cast<void>(condition_set_rules);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
