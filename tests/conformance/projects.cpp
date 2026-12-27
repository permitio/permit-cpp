#include <permit/services/projects.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ProjectsService projects(const Handle& handle) { return handle.client().projects(); }

ListOptions list_options(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_projects(Calls& calls) {
  calls.add_list(
      "projects.list",
      [](const Handle& handle, Arguments& args) {
        return projects(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return projects(handle).all(list_options(args));
      });
  calls.add("projects.get", [](const Handle& handle, Arguments& args) {
    return projects(handle).get(args.path("proj_id"));
  });
  calls.add("projects.create", [](const Handle& handle, Arguments& args) {
    return projects(handle).create(args.body<ProjectCreate>());
  });
  calls.add("projects.update", [](const Handle& handle, Arguments& args) {
    return projects(handle).update(args.path("proj_id"), args.body<ProjectUpdate>());
  });
  calls.add("projects.delete", [](const Handle& handle, Arguments& args) {
    projects(handle).remove(args.path("proj_id"));
  });
}

}  // namespace permit::test
