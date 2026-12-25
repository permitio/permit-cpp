#include <permit/services/resource_actions.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceActionListOptions list_options(Arguments& args) {
  ResourceActionListOptions options;
  args.paging(options);
  args.attributes(options.attributes);
  return options;
}

}  // namespace

void add_resource_actions(Calls& calls) {
  calls.add_list(
      "resourceActions.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().resource_actions().list(args.path("resource_id"),
                                                       list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().resource_actions().all(args.path("resource_id"), list_options(args));
      });
  calls.add("resourceActions.get", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_actions().get(args.path("resource_id"), args.path("action_id"));
  });
  calls.add("resourceActions.create", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_actions().create(args.path("resource_id"),
                                                     args.body<ResourceActionCreate>());
  });
  calls.add("resourceActions.update", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_actions().update(
        args.path("resource_id"), args.path("action_id"), args.body<ResourceActionUpdate>());
  });
  calls.add("resourceActions.delete", [](const Handle& handle, Arguments& args) {
    handle.client().resource_actions().remove(args.path("resource_id"), args.path("action_id"));
  });
}

}  // namespace permit::test
