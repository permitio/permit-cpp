#include <permit/services/users.h>

#include <optional>
#include <string>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {

template <>
struct Returned<UserSyncResult> {
  static nlohmann::json write(const UserSyncResult& value) {
    return {{"user", Returned<UserRead>::write(value.user)}, {"created", value.created}};
  }
};

namespace {

UsersService users(const Handle& handle) { return handle.waiting(handle.client().users()); }

UserListOptions list_options(Arguments& args) {
  UserListOptions options;
  args.paging(options);
  args.query("search", options.search);
  args.query("search_operator", options.search_operator);
  args.query("role", options.role);
  args.query("include_resource_instance_roles", options.include_resource_instance_roles);
  return options;
}

Paged<RoleAssignmentRead> assigned_roles(const Handle& handle, Arguments& args) {
  std::optional<std::string> user;
  std::optional<std::string> tenant;
  args.query("user", user);
  args.query("tenant", tenant);
  return users(handle).get_assigned_roles(user.value_or(""), tenant);
}

}  // namespace

void add_users(Calls& calls) {
  calls.add_list(
      "users.list",
      [](const Handle& handle, Arguments& args) { return users(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return users(handle).all(list_options(args)); });
  calls.add("users.get", [](const Handle& handle, Arguments& args) {
    return users(handle).get(args.path("user_id"));
  });
  calls.add("users.create", [](const Handle& handle, Arguments& args) {
    return users(handle).create(args.body<UserCreate>());
  });
  calls.add("users.update", [](const Handle& handle, Arguments& args) {
    return users(handle).update(args.path("user_id"), args.body<UserUpdate>());
  });
  calls.add("users.sync", [](const Handle& handle, Arguments& args) {
    return users(handle).sync(args.body<UserCreate>());
  });
  calls.add("users.delete", [](const Handle& handle, Arguments& args) {
    users(handle).remove(args.path("user_id"));
  });
  calls.add("users.assignRole", [](const Handle& handle, Arguments& args) {
    return users(handle).assign_role(args.path("user_id"), args.body<UserRoleCreate>());
  });
  calls.add("users.unassignRole", [](const Handle& handle, Arguments& args) {
    users(handle).unassign_role(args.path("user_id"), args.body<UserRoleRemove>());
  });
  // It has only an iterator, so one call reads every item.
  calls.add_list(
      "users.getAssignedRoles",
      [](const Handle& handle, Arguments& args) {
        const Paged<RoleAssignmentRead> roles = assigned_roles(handle, args);
        return std::vector<RoleAssignmentRead>(roles.begin(), roles.end());
      },
      &assigned_roles);
  calls.add("users.bulkCreate", [](const Handle& handle, Arguments& args) {
    users(handle).bulk_create(args.body<std::vector<UserCreate>>());
  });
  calls.add("users.bulkReplace", [](const Handle& handle, Arguments& args) {
    users(handle).bulk_replace(args.body<std::vector<UserCreate>>());
  });
  calls.add("users.bulkDelete", [](const Handle& handle, Arguments& args) {
    users(handle).bulk_delete(args.body<std::vector<std::string>>());
  });
}

}  // namespace permit::test
