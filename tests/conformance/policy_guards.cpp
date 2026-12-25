#include <permit/services/policy_guards.h>

#include <chrono>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

PolicyGuardsService guards(const Handle& handle) { return handle.client().policy_guards(); }

ListOptions list_options(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

/// The method needs a wait. A case without one means that the API replies at once.
std::chrono::milliseconds wait(Arguments& args) {
  return args.wait().value_or(std::chrono::milliseconds(0));
}

}  // namespace

void add_policy_guards(Calls& calls) {
  calls.add_list(
      "policyGuards.listScopes",
      [](const Handle& handle, Arguments& args) {
        return guards(handle).list_scopes(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return guards(handle).all_scopes(list_options(args));
      });
  calls.add("policyGuards.getScope", [](const Handle& handle, Arguments& args) {
    return guards(handle).get_scope(args.path("policy_guard_scope_id"));
  });
  calls.add("policyGuards.createScope", [](const Handle& handle, Arguments& args) {
    return guards(handle).create_scope(args.body<PolicyGuardScopeCreate>());
  });
  calls.add("policyGuards.deleteScope", [](const Handle& handle, Arguments& args) {
    guards(handle).delete_scope(args.path("policy_guard_scope_id"));
  });
  calls.add("policyGuards.associateProject", [](const Handle& handle, Arguments& args) {
    return guards(handle).associate_project(args.path("policy_guard_scope_id"),
                                            args.body<PolicyGuardScopeAssociate>(), wait(args));
  });
  calls.add("policyGuards.disassociateProject", [](const Handle& handle, Arguments& args) {
    guards(handle).disassociate_project(args.path("policy_guard_scope_id"),
                                        args.body<PolicyGuardScopeAssociate>());
  });
  calls.add_list(
      "policyGuards.listRules",
      [](const Handle& handle, Arguments& args) {
        return guards(handle).list_rules(args.path("policy_guard_scope_id"), list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return guards(handle).all_rules(args.path("policy_guard_scope_id"), list_options(args));
      });
  calls.add("policyGuards.createRule", [](const Handle& handle, Arguments& args) {
    return guards(handle).create_rule(args.path("policy_guard_scope_id"),
                                      args.body<PolicyGuardRuleCreate>(), wait(args));
  });
  calls.add("policyGuards.deleteRule", [](const Handle& handle, Arguments& args) {
    guards(handle).delete_rule(args.path("policy_guard_scope_id"),
                               args.body<PolicyGuardRuleItem>());
  });
}

}  // namespace permit::test
