#include <permit/services/resource_roles.h>

#include <string>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceRolesService roles(const Handle& handle) { return handle.client().resource_roles(); }

ListOptions list_options(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_resource_roles(Calls& calls) {
  calls.add_list(
      "resourceRoles.list",
      [](const Handle& handle, Arguments& args) {
        return roles(handle).list(args.path("resource_id"), list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return roles(handle).all(args.path("resource_id"), list_options(args));
      });
  calls.add("resourceRoles.get", [](const Handle& handle, Arguments& args) {
    return roles(handle).get(args.path("resource_id"), args.path("role_id"));
  });
  calls.add("resourceRoles.create", [](const Handle& handle, Arguments& args) {
    return roles(handle).create(args.path("resource_id"), args.body<ResourceRoleCreate>());
  });
  calls.add("resourceRoles.update", [](const Handle& handle, Arguments& args) {
    return roles(handle).update(args.path("resource_id"), args.path("role_id"),
                                args.body<ResourceRoleUpdate>());
  });
  calls.add("resourceRoles.delete", [](const Handle& handle, Arguments& args) {
    roles(handle).remove(args.path("resource_id"), args.path("role_id"));
  });
  calls.add("resourceRoles.ancestors", [](const Handle& handle, Arguments& args) {
    return roles(handle).ancestors(args.path("resource_id"), args.path("role_id"));
  });
  calls.add("resourceRoles.descendants", [](const Handle& handle, Arguments& args) {
    return roles(handle).descendants(args.path("resource_id"), args.path("role_id"));
  });
  calls.add("resourceRoles.assignPermissions", [](const Handle& handle, Arguments& args) {
    return roles(handle).assign_permissions(args.path("resource_id"), args.path("role_id"),
                                            args.body<std::vector<std::string>>());
  });
  calls.add("resourceRoles.removePermissions", [](const Handle& handle, Arguments& args) {
    return roles(handle).remove_permissions(args.path("resource_id"), args.path("role_id"),
                                            args.body<std::vector<std::string>>());
  });
  calls.add("resourceRoles.createRoleDerivation", [](const Handle& handle, Arguments& args) {
    return roles(handle).create_role_derivation(args.path("resource_id"), args.path("role_id"),
                                                args.body<DerivedRoleRuleCreate>());
  });
  calls.add("resourceRoles.deleteRoleDerivation", [](const Handle& handle, Arguments& args) {
    roles(handle).delete_role_derivation(args.path("resource_id"), args.path("role_id"),
                                         args.body<DerivedRoleRuleDelete>());
  });
  calls.add(
      "resourceRoles.updateRoleDerivationConditions", [](const Handle& handle, Arguments& args) {
        return roles(handle).update_role_derivation_conditions(
            args.path("resource_id"), args.path("role_id"), args.body<RoleDerivationSettings>());
      });
}

}  // namespace permit::test
