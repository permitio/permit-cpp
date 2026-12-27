#include <permit/services/resource_action_groups.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceActionGroupListOptions list_options(Arguments& args) {
  ResourceActionGroupListOptions options;
  args.paging(options);
  args.attributes(options.attributes);
  return options;
}

}  // namespace

void add_resource_action_groups(Calls& calls) {
  calls.add_list(
      "resourceActionGroups.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().resource_action_groups().list(args.path("resource_id"),
                                                             list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().resource_action_groups().all(args.path("resource_id"),
                                                            list_options(args));
      });
  calls.add("resourceActionGroups.get", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_action_groups().get(args.path("resource_id"),
                                                        args.path("action_group_id"));
  });
  calls.add("resourceActionGroups.create", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_action_groups().create(args.path("resource_id"),
                                                           args.body<ResourceActionGroupCreate>());
  });
  calls.add("resourceActionGroups.update", [](const Handle& handle, Arguments& args) {
    return handle.client().resource_action_groups().update(args.path("resource_id"),
                                                           args.path("action_group_id"),
                                                           args.body<ResourceActionGroupUpdate>());
  });
  calls.add("resourceActionGroups.delete", [](const Handle& handle, Arguments& args) {
    handle.client().resource_action_groups().remove(args.path("resource_id"),
                                                    args.path("action_group_id"));
  });
}

}  // namespace permit::test
