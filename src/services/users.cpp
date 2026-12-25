#include <permit/services/users.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "json/text.h"
#include "services/assigning.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

Call list_call(const UserListOptions& options) {
  Call call = Call::fact(routes::list_users);
  // An empty role is a filter: it lists the users without a role.
  call.query.add_flag("include_resource_instance_roles", options.include_resource_instance_roles)
      .add("role", options.role)
      .add_key("search", options.search);
  if (options.search_operator) {
    call.query.add_key("search_operator", options.search_operator->value());
  }
  return call;
}

/// Makes the call of a route that takes the definitions of several users.
Call bulk_call(const Route& route, const std::vector<UserCreate>& users) {
  Call call = Call::fact(route);
  call.body = JsonObject{{"operations", Codec<std::vector<UserCreate>>::write(users)}};
  return call;
}

}  // namespace

Page<UserRead> UsersService::list(const UserListOptions& options) const {
  api_->require_open();
  return api_->list<UserRead>(list_call(options), detail::paging(options));
}

Paged<UserRead> UsersService::all(const UserListOptions& options) const {
  api_->require_open();
  return api_->all<UserRead>(list_call(options), detail::paging(options));
}

UserRead UsersService::get(std::string_view user) const {
  return api_->read<UserRead>(Call::fact(routes::get_user, {user}));
}

UserRead UsersService::create(const UserCreate& user) const {
  api_->require_open();
  Call call = Call::fact(routes::create_user);
  call.body = Codec<UserCreate>::write(user);
  return api_->read<UserRead>(call);
}

UserRead UsersService::update(std::string_view user, const UserUpdate& changes) const {
  Call call = Call::fact(routes::update_user, {user});
  call.body = Codec<UserUpdate>::write(changes);
  return api_->read<UserRead>(call);
}

UserSyncResult UsersService::sync(const UserCreate& user) const {
  api_->require_open();
  Call call = Call::fact(routes::replace_user, {user.key});
  call.body = Codec<UserCreate>::write(user);
  const detail::Reply reply = api_->send(call, api_->deadline(call));
  return {api_->decode<UserRead>(call, reply), reply.status == 201};
}

void UsersService::remove(std::string_view user) const {
  api_->run(Call::fact(routes::delete_user, {user}));
}

RoleAssignmentRead UsersService::assign_role(std::string_view user,
                                             const UserRoleCreate& role) const {
  api_->require_open();
  return api_->read<RoleAssignmentRead>(
      detail::assigning(routes::assign_role_to_user, role, {user}));
}

void UsersService::unassign_role(std::string_view user, const UserRoleRemove& role) const {
  api_->require_open();
  Call call = Call::fact(routes::unassign_role_from_user, {user});
  call.body = Codec<UserRoleRemove>::write(role);
  api_->run(call);
}

Paged<RoleAssignmentRead> UsersService::get_assigned_roles(
    std::string_view user, std::optional<std::string_view> tenant) const {
  api_->require_open();
  Call call = Call::in_scope(routes::list_role_assignments);
  detail::require_text(call.route.operation, "user", user);
  call.query.add_key("tenant", std::optional<std::string>(tenant)).add("user", std::string(user));
  return api_->all<RoleAssignmentRead>(std::move(call), {},
                                       detail::Caller::max_per_page_of_role_assignments);
}

void UsersService::bulk_create(const std::vector<UserCreate>& users) const {
  api_->require_open();
  api_->run(bulk_call(routes::bulk_create_users, users));
}

void UsersService::bulk_replace(const std::vector<UserCreate>& users) const {
  api_->require_open();
  api_->run(bulk_call(routes::bulk_replace_users, users));
}

void UsersService::bulk_delete(const std::vector<std::string>& users) const {
  Call call = Call::fact(routes::bulk_delete_users);
  call.body = JsonObject{{"idents", Codec<std::vector<std::string>>::write(users)}};
  api_->run(call);
}

UsersService UsersService::wait_for_sync(const SyncWait& wait) const {
  return UsersService(api_->with_wait(wait));
}

}  // namespace permit
