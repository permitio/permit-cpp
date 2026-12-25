// Gets the service `condition_sets` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/condition_sets.h>

int main() {
  try {
    const permit::Client client;
    const permit::ConditionSetsService condition_sets = client.condition_sets();
    static_cast<void>(condition_sets);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
