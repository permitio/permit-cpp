#include <permit/services/condition_set_rules.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ConditionSetRulesService rules(const Handle& handle) {
  return handle.client().condition_set_rules();
}

ConditionSetRuleListOptions list_options(Arguments& args) {
  ConditionSetRuleListOptions options;
  args.paging(options);
  args.query("user_set", options.user_set);
  args.query("permission", options.permission);
  args.query("resource_set", options.resource_set);
  return options;
}

}  // namespace

void add_condition_set_rules(Calls& calls) {
  calls.add_list(
      "conditionSetRules.list",
      [](const Handle& handle, Arguments& args) { return rules(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return rules(handle).all(list_options(args)); });
  calls.add("conditionSetRules.create", [](const Handle& handle, Arguments& args) {
    return rules(handle).create(args.body<ConditionSetRuleCreate>());
  });
  calls.add("conditionSetRules.delete", [](const Handle& handle, Arguments& args) {
    rules(handle).remove(args.body<ConditionSetRuleRemove>());
  });
}

}  // namespace permit::test
