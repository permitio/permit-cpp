#include <permit/services/environments.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

EnvironmentsService environments(const Handle& handle) { return handle.client().environments(); }

ListOptions list_options(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_environments(Calls& calls) {
  calls.add_list(
      "environments.list",
      [](const Handle& handle, Arguments& args) {
        return environments(handle).list(args.path("proj_id"), list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return environments(handle).all(args.path("proj_id"), list_options(args));
      });
  calls.add("environments.get", [](const Handle& handle, Arguments& args) {
    return environments(handle).get(args.path("proj_id"), args.path("env_id"));
  });
  calls.add("environments.create", [](const Handle& handle, Arguments& args) {
    return environments(handle).create(args.path("proj_id"), args.body<EnvironmentCreate>());
  });
  calls.add("environments.update", [](const Handle& handle, Arguments& args) {
    return environments(handle).update(args.path("proj_id"), args.path("env_id"),
                                       args.body<EnvironmentUpdate>());
  });
  calls.add("environments.delete", [](const Handle& handle, Arguments& args) {
    environments(handle).remove(args.path("proj_id"), args.path("env_id"));
  });
  calls.add("environments.stats", [](const Handle& handle, Arguments& args) {
    return environments(handle).stats(args.path("proj_id"), args.path("env_id"));
  });
  calls.add("environments.copy", [](const Handle& handle, Arguments& args) {
    return environments(handle).copy(args.path("proj_id"), args.path("env_id"),
                                     args.body<EnvironmentCopy>());
  });
  calls.add("environments.startCopy", [](const Handle& handle, Arguments& args) {
    return environments(handle).start_copy(args.path("proj_id"), args.path("env_id"),
                                           args.body<EnvironmentCopy>(), args.wait());
  });
  calls.add("environments.getCopyResult", [](const Handle& handle, Arguments& args) {
    return environments(handle).get_copy_result(args.path("proj_id"), args.path("env_id"),
                                                args.path("task_id"), args.wait());
  });
}

}  // namespace permit::test
