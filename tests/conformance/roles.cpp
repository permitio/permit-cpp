#include <permit/services/roles.h>

#include <string>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

RolesService roles(const Handle& handle) { return handle.client().roles(); }

RoleListOptions list_options(Arguments& args) {
  RoleListOptions options;
  args.paging(options);
  args.query("search", options.search);
  args.attributes(options.attributes);
  args.query("include_total_count", options.include_total_count);
  return options;
}

}  // namespace

void add_roles(Calls& calls) {
  calls.add_list(
      "roles.list",
      [](const Handle& handle, Arguments& args) { return roles(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return roles(handle).all(list_options(args)); });
  calls.add("roles.get", [](const Handle& handle, Arguments& args) {
    return roles(handle).get(args.path("role_id"));
  });
  calls.add("roles.create", [](const Handle& handle, Arguments& args) {
    return roles(handle).create(args.body<RoleCreate>());
  });
  calls.add("roles.update", [](const Handle& handle, Arguments& args) {
    return roles(handle).update(args.path("role_id"), args.body<RoleUpdate>());
  });
  calls.add("roles.delete", [](const Handle& handle, Arguments& args) {
    roles(handle).remove(args.path("role_id"));
  });
  calls.add("roles.ancestors", [](const Handle& handle, Arguments& args) {
    return roles(handle).ancestors(args.path("role_id"));
  });
  calls.add("roles.descendants", [](const Handle& handle, Arguments& args) {
    return roles(handle).descendants(args.path("role_id"));
  });
  calls.add("roles.assignPermissions", [](const Handle& handle, Arguments& args) {
    return roles(handle).assign_permissions(args.path("role_id"),
                                            args.body<std::vector<std::string>>());
  });
  calls.add("roles.removePermissions", [](const Handle& handle, Arguments& args) {
    return roles(handle).remove_permissions(args.path("role_id"),
                                            args.body<std::vector<std::string>>());
  });
  calls.add("roles.bulkReplace", [](const Handle& handle, Arguments& args) {
    return roles(handle).bulk_replace(args.body<std::vector<RoleCreateBulk>>());
  });
}

}  // namespace permit::test
