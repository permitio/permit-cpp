// Guards a project, and locks a permission in all of its environments. PERMIT_API_KEY is the key of
// an organization without a guard scope, which has the project `shop`. The environments have the
// role `viewer` and the resource `document`. The role keeps the permission after the example.
//
// Policy guards are early access: they can change in any version.

#include <chrono>
#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/policy_guards.h>

int main() {
  try {
    const permit::Client client;
    const permit::PolicyGuardsService guards = client.policy_guards();

    permit::PolicyGuardScopeCreate company("company");
    company.policy_guard_scope_details = {permit::PolicyGuardScopeDetailCreate("shop")};
    guards.create_scope(company);

    // The API creates the rule in a task, and waits at most 10 seconds for it here. A task that
    // failed does not throw.
    permit::PolicyGuardRuleCreate viewers_read("document", "read", true);
    viewers_read.role_key = "viewer";
    const permit::TaskResultPolicyGuardScopeRead task =
        guards.create_rule("company", viewers_read, std::chrono::seconds(10));
    if (task.status != permit::TaskStatus::success) {
      std::cout << "The rule is not there yet: " << task.status << '\n';
    }

    for (const permit::PolicyGuardRuleRead& rule : guards.all_rules("company")) {
      std::cout << rule.role_key.value_or("a user set") << (rule.is_allowed ? " may " : " may not ")
                << rule.action_key << " a " << rule.resource_key << '\n';
    }

    guards.delete_scope("company");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
