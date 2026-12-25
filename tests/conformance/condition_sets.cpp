#include <permit/services/condition_sets.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ConditionSetsService sets(const Handle& handle) { return handle.client().condition_sets(); }

ConditionSetListOptions list_options(Arguments& args) {
  ConditionSetListOptions options;
  args.paging(options);
  args.query("type", options.type);
  args.query("search", options.search);
  args.query("include_total_count", options.include_total_count);
  return options;
}

}  // namespace

void add_condition_sets(Calls& calls) {
  calls.add_list(
      "conditionSets.list",
      [](const Handle& handle, Arguments& args) { return sets(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return sets(handle).all(list_options(args)); });
  calls.add("conditionSets.get", [](const Handle& handle, Arguments& args) {
    return sets(handle).get(args.path("condition_set_id"));
  });
  calls.add("conditionSets.create", [](const Handle& handle, Arguments& args) {
    return sets(handle).create(args.body<ConditionSetCreate>());
  });
  calls.add("conditionSets.update", [](const Handle& handle, Arguments& args) {
    return sets(handle).update(args.path("condition_set_id"), args.body<ConditionSetUpdate>());
  });
  calls.add("conditionSets.delete", [](const Handle& handle, Arguments& args) {
    sets(handle).remove(args.path("condition_set_id"));
  });
  calls.add("conditionSets.ancestors", [](const Handle& handle, Arguments& args) {
    return sets(handle).ancestors(args.path("condition_set_id"));
  });
  calls.add("conditionSets.descendants", [](const Handle& handle, Arguments& args) {
    return sets(handle).descendants(args.path("condition_set_id"));
  });
}

}  // namespace permit::test
