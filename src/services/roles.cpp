#include <permit/services/roles.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "services/related_roles.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

Call list_call(const RoleListOptions& options) {
  Call call = Call::in_scope(routes::list_roles);
  call.query.add_attributes(options.attributes)
      .add_flag("include_total_count", options.include_total_count)
      .add_key("search", options.search);
  return call;
}

/// Makes the call of a route that takes a list of permissions.
Call permissions_call(const Route& route, std::string_view role,
                      const std::vector<std::string>& permissions) {
  Call call = Call::in_scope(route, {role});
  call.body = JsonObject{{"permissions", Codec<std::vector<std::string>>::write(permissions)}};
  return call;
}

}  // namespace

Page<RoleRead> RolesService::list(const RoleListOptions& options) const {
  api_->require_open();
  return api_->list<RoleRead>(list_call(options), detail::paging(options));
}

Paged<RoleRead> RolesService::all(const RoleListOptions& options) const {
  api_->require_open();
  return api_->all<RoleRead>(list_call(options), detail::paging(options));
}

RoleRead RolesService::get(std::string_view role) const {
  return api_->read<RoleRead>(Call::in_scope(routes::get_role, {role}));
}

RoleRead RolesService::create(const RoleCreate& role) const {
  Call call = Call::in_scope(routes::create_role);
  call.body = Codec<RoleCreate>::write(role);
  return api_->read<RoleRead>(call);
}

RoleRead RolesService::update(std::string_view role, const RoleUpdate& changes) const {
  Call call = Call::in_scope(routes::update_role, {role});
  call.body = Codec<RoleUpdate>::write(changes);
  return api_->read<RoleRead>(call);
}

void RolesService::remove(std::string_view role) const {
  api_->run(Call::in_scope(routes::delete_role, {role}));
}

std::vector<RoleRead> RolesService::ancestors(std::string_view role) const {
  return detail::read_related_roles<RoleRead>(*api_,
                                              Call::in_scope(routes::get_role_ancestors, {role}));
}

std::vector<RoleRead> RolesService::descendants(std::string_view role) const {
  return detail::read_related_roles<RoleRead>(*api_,
                                              Call::in_scope(routes::get_role_descendants, {role}));
}

RoleRead RolesService::assign_permissions(std::string_view role,
                                          const std::vector<std::string>& permissions) const {
  return api_->read<RoleRead>(
      permissions_call(routes::assign_permissions_to_role, role, permissions));
}

RoleRead RolesService::remove_permissions(std::string_view role,
                                          const std::vector<std::string>& permissions) const {
  return api_->read<RoleRead>(
      permissions_call(routes::remove_permissions_from_role, role, permissions));
}

RoleCreateBulkOperationResult RolesService::bulk_replace(
    const std::vector<RoleCreateBulk>& roles) const {
  Call call = Call::in_scope(routes::bulk_create_or_replace_roles);
  call.body = JsonObject{{"operations", Codec<std::vector<RoleCreateBulk>>::write(roles)}};
  return api_->read<RoleCreateBulkOperationResult>(call);
}

}  // namespace permit
