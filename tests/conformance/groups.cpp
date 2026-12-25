#include <permit/services/groups.h>

#include <string>
#include <string_view>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

GroupsService groups(const Handle& handle) { return handle.client().groups(); }

GroupListOptions list_options(Arguments& args) {
  GroupListOptions options;
  args.paging(options);
  args.query("tenant", options.tenant);
  args.query("resource", options.resource);
  args.query("search", options.search);
  return options;
}

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

/// Adds a list of one group, such as its users, with the iterator of the same items.
template <class T>
void add_list_of_group(Calls& calls, const std::string& name,
                       Page<T> (GroupsService::*list)(std::string_view, const ListOptions&) const,
                       Paged<T> (GroupsService::*all)(std::string_view, const ListOptions&) const) {
  calls.add_list(
      name,
      [list](const Handle& handle, Arguments& args) {
        return (groups(handle).*list)(args.path("group_instance_key"), paging(args));
      },
      [all](const Handle& handle, Arguments& args) {
        return (groups(handle).*all)(args.path("group_instance_key"), paging(args));
      });
}

}  // namespace

void add_groups(Calls& calls) {
  calls.add_list(
      "groups.list",
      [](const Handle& handle, Arguments& args) { return groups(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return groups(handle).all(list_options(args)); });
  calls.add("groups.get", [](const Handle& handle, Arguments& args) {
    return groups(handle).get(args.path("group_instance_key"));
  });
  calls.add("groups.create", [](const Handle& handle, Arguments& args) {
    return groups(handle).create(args.body<GroupCreate>());
  });
  calls.add("groups.delete", [](const Handle& handle, Arguments& args) {
    groups(handle).remove(args.path("group_instance_key"));
  });
  calls.add("groups.assignUserToGroup", [](const Handle& handle, Arguments& args) {
    return groups(handle).assign_user_to_group(
        args.path("user_id"), args.path("group_instance_key"), args.body<GroupAssignUser>());
  });
  calls.add("groups.removeUserFromGroup", [](const Handle& handle, Arguments& args) {
    groups(handle).remove_user_from_group(args.path("user_id"), args.path("group_instance_key"),
                                          args.body<GroupAssignUser>());
  });
  calls.add("groups.assignRoleToGroup", [](const Handle& handle, Arguments& args) {
    return groups(handle).assign_role_to_group(args.path("group_instance_key"),
                                               args.body<GroupAddRole>());
  });
  calls.add("groups.removeRoleFromGroup", [](const Handle& handle, Arguments& args) {
    groups(handle).remove_role_from_group(args.path("group_instance_key"),
                                          args.body<GroupAddRole>());
  });
  calls.add("groups.joinGroup", [](const Handle& handle, Arguments& args) {
    return groups(handle).join_group(args.path("group_instance_key"), args.body<GroupAssignment>());
  });
  calls.add("groups.leaveGroup", [](const Handle& handle, Arguments& args) {
    groups(handle).leave_group(args.path("group_instance_key"), args.body<GroupAssignment>());
  });
  add_list_of_group(calls, "groups.listUsers", &GroupsService::list_users,
                    &GroupsService::all_users);
  add_list_of_group(calls, "groups.listRoles", &GroupsService::list_roles,
                    &GroupsService::all_roles);
  add_list_of_group(calls, "groups.listChildren", &GroupsService::list_children,
                    &GroupsService::all_children);
  add_list_of_group(calls, "groups.listParents", &GroupsService::list_parents,
                    &GroupsService::all_parents);
}

}  // namespace permit::test
