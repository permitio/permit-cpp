#include <permit/services/resource_instances.h>

#include <string>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceInstancesService instances(const Handle& handle) {
  return handle.waiting(handle.client().resource_instances());
}

ResourceInstanceListOptions list_options(Arguments& args) {
  ResourceInstanceListOptions options;
  args.paging(options);
  args.query("tenant", options.tenant);
  args.query("resource", options.resource);
  args.query("search", options.search);
  return options;
}

}  // namespace

void add_resource_instances(Calls& calls) {
  calls.add_list(
      "resourceInstances.list",
      [](const Handle& handle, Arguments& args) {
        return instances(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return instances(handle).all(list_options(args));
      });
  calls.add_list(
      "resourceInstances.listDetailed",
      [](const Handle& handle, Arguments& args) {
        return instances(handle).list_detailed(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return instances(handle).all_detailed(list_options(args));
      });
  calls.add("resourceInstances.get", [](const Handle& handle, Arguments& args) {
    return instances(handle).get(args.path("instance_id"));
  });
  calls.add("resourceInstances.create", [](const Handle& handle, Arguments& args) {
    return instances(handle).create(args.body<ResourceInstanceCreate>());
  });
  calls.add("resourceInstances.update", [](const Handle& handle, Arguments& args) {
    return instances(handle).update(args.path("instance_id"), args.body<ResourceInstanceUpdate>());
  });
  calls.add("resourceInstances.delete", [](const Handle& handle, Arguments& args) {
    instances(handle).remove(args.path("instance_id"));
  });
  calls.add("resourceInstances.bulkReplace", [](const Handle& handle, Arguments& args) {
    instances(handle).bulk_replace(args.body<std::vector<ResourceInstanceCreate>>());
  });
  calls.add("resourceInstances.bulkDelete", [](const Handle& handle, Arguments& args) {
    instances(handle).bulk_delete(args.body<std::vector<std::string>>());
  });
}

}  // namespace permit::test
