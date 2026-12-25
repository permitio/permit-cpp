#include <permit/services/groups.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const GroupListOptions& options) {
  Call call = Call::in_scope(routes::list_direct_group);
  call.query.add_key("resource", options.resource)
      .add_key("search", options.search)
      .add_key("tenant", options.tenant);
  return call;
}

}  // namespace

Page<GroupRead> GroupsService::list(const GroupListOptions& options) const {
  api_->require_open();
  return api_->list<GroupRead>(list_call(options), detail::paging(options));
}

Paged<GroupRead> GroupsService::all(const GroupListOptions& options) const {
  api_->require_open();
  return api_->all<GroupRead>(list_call(options), detail::paging(options));
}

GroupRead GroupsService::get(std::string_view group) const {
  return api_->read<GroupRead>(Call::in_scope(routes::get_direct_group, {group}));
}

GroupWithMembers GroupsService::create(const GroupCreate& group) const {
  Call call = Call::in_scope(routes::create_group);
  call.body = Codec<GroupCreate>::write(group);
  return api_->read<GroupWithMembers>(call);
}

void GroupsService::remove(std::string_view group) const {
  api_->run(Call::in_scope(routes::delete_group, {group}));
}

GroupWithMembers GroupsService::assign_user_to_group(std::string_view user, std::string_view group,
                                                     const GroupAssignUser& assignment) const {
  Call call = Call::in_scope(routes::assign_user_to_group, {group, user});
  call.body = Codec<GroupAssignUser>::write(assignment);
  return api_->read<GroupWithMembers>(call);
}

void GroupsService::remove_user_from_group(std::string_view user, std::string_view group,
                                           const GroupAssignUser& assignment) const {
  Call call = Call::in_scope(routes::remove_user_from_group, {group, user});
  call.body = Codec<GroupAssignUser>::write(assignment);
  api_->run(call);
}

Page<GroupUserRead> GroupsService::list_users(std::string_view group,
                                              const ListOptions& options) const {
  return api_->list<GroupUserRead>(Call::in_scope(routes::list_group_users, {group}), options);
}

Paged<GroupUserRead> GroupsService::all_users(std::string_view group,
                                              const ListOptions& options) const {
  return api_->all<GroupUserRead>(Call::in_scope(routes::list_group_users, {group}), options);
}

GroupWithMembers GroupsService::assign_role_to_group(std::string_view group,
                                                     const GroupAddRole& role) const {
  api_->require_open();
  Call call = Call::in_scope(routes::assign_role_to_group, {group});
  call.body = Codec<GroupAddRole>::write(role);
  return api_->read<GroupWithMembers>(call);
}

void GroupsService::remove_role_from_group(std::string_view group, const GroupAddRole& role) const {
  api_->require_open();
  Call call = Call::in_scope(routes::remove_role_from_group, {group});
  call.body = Codec<GroupAddRole>::write(role);
  api_->run(call);
}

Page<GroupRoleRead> GroupsService::list_roles(std::string_view group,
                                              const ListOptions& options) const {
  return api_->list<GroupRoleRead>(Call::in_scope(routes::list_group_roles, {group}), options);
}

Paged<GroupRoleRead> GroupsService::all_roles(std::string_view group,
                                              const ListOptions& options) const {
  return api_->all<GroupRoleRead>(Call::in_scope(routes::list_group_roles, {group}), options);
}

GroupWithMembers GroupsService::join_group(std::string_view member,
                                           const GroupAssignment& group) const {
  Call call = Call::in_scope(routes::assign_group_to_group, {member});
  call.body = Codec<GroupAssignment>::write(group);
  return api_->read<GroupWithMembers>(call);
}

void GroupsService::leave_group(std::string_view member, const GroupAssignment& group) const {
  Call call = Call::in_scope(routes::remove_group_from_group, {member});
  call.body = Codec<GroupAssignment>::write(group);
  api_->run(call);
}

Page<GroupRead> GroupsService::list_children(std::string_view group,
                                             const ListOptions& options) const {
  return api_->list<GroupRead>(Call::in_scope(routes::list_group_children, {group}), options);
}

Paged<GroupRead> GroupsService::all_children(std::string_view group,
                                             const ListOptions& options) const {
  return api_->all<GroupRead>(Call::in_scope(routes::list_group_children, {group}), options);
}

Page<GroupRead> GroupsService::list_parents(std::string_view group,
                                            const ListOptions& options) const {
  return api_->list<GroupRead>(Call::in_scope(routes::list_group_parents, {group}), options);
}

Paged<GroupRead> GroupsService::all_parents(std::string_view group,
                                            const ListOptions& options) const {
  return api_->all<GroupRead>(Call::in_scope(routes::list_group_parents, {group}), options);
}

}  // namespace permit
