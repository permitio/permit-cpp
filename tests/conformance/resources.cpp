#include <permit/services/resources.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceListOptions list_options(Arguments& args) {
  ResourceListOptions options;
  args.paging(options);
  args.query("search", options.search);
  args.attributes(options.attributes);
  args.query("include_built_in", options.include_built_in);
  args.query("include_total_count", options.include_total_count);
  return options;
}

}  // namespace

void add_resources(Calls& calls) {
  calls.add_list(
      "resources.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().resources().list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().resources().all(list_options(args));
      });
  calls.add("resources.get", [](const Handle& handle, Arguments& args) {
    return handle.client().resources().get(args.path("resource_id"));
  });
  calls.add("resources.create", [](const Handle& handle, Arguments& args) {
    return handle.client().resources().create(args.body<ResourceCreate>());
  });
  calls.add("resources.update", [](const Handle& handle, Arguments& args) {
    return handle.client().resources().update(args.path("resource_id"),
                                              args.body<ResourceUpdate>());
  });
  calls.add("resources.replace", [](const Handle& handle, Arguments& args) {
    return handle.client().resources().replace(args.path("resource_id"),
                                               args.body<ResourceReplace>());
  });
  calls.add("resources.delete", [](const Handle& handle, Arguments& args) {
    handle.client().resources().remove(args.path("resource_id"));
  });
}

}  // namespace permit::test
