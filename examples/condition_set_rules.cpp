// Lets the users of one set read the documents of another. It needs PERMIT_API_KEY, and an
// environment with the user set `employees` and the resource set `public_documents`.
// condition_sets.cpp shows how to create such sets.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/errors.h>
#include <permit/services/condition_set_rules.h>

int main() {
  try {
    const permit::Client client;
    const permit::ConditionSetRulesService rules = client.condition_set_rules();

    bool is_new = true;
    try {
      rules.create(
          permit::ConditionSetRuleCreate("employees", "document:read", "public_documents"));
    } catch (const permit::ConflictError&) {
      is_new = false;  // There is already such a rule.
    }

    permit::ConditionSetRuleListOptions of_employees;
    of_employees.user_set = "employees";
    for (const permit::ConditionSetRuleRead& rule : rules.all(of_employees)) {
      std::cout << rule.permission << " on " << rule.resource_set << '\n';
    }

    if (is_new) {
      rules.remove(
          permit::ConditionSetRuleRemove("employees", "document:read", "public_documents"));
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
