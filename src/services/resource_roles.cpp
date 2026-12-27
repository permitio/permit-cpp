#include <permit/services/resource_roles.h>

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

Call list_call(std::string_view resource) {
  return Call::in_scope(routes::list_resource_roles, {resource});
}

/// Makes the call of a route that takes a list of permissions.
Call permissions_call(const Route& route, std::string_view resource, std::string_view role,
                      const std::vector<std::string>& permissions) {
  Call call = Call::in_scope(route, {resource, role});
  call.body = JsonObject{{"permissions", Codec<std::vector<std::string>>::write(permissions)}};
  return call;
}

}  // namespace

Page<ResourceRoleRead> ResourceRolesService::list(std::string_view resource,
                                                  const ListOptions& options) const {
  return api_->list<ResourceRoleRead>(list_call(resource), options);
}

Paged<ResourceRoleRead> ResourceRolesService::all(std::string_view resource,
                                                  const ListOptions& options) const {
  return api_->all<ResourceRoleRead>(list_call(resource), options);
}

ResourceRoleRead ResourceRolesService::get(std::string_view resource, std::string_view role) const {
  return api_->read<ResourceRoleRead>(Call::in_scope(routes::get_resource_role, {resource, role}));
}

ResourceRoleRead ResourceRolesService::create(std::string_view resource,
                                              const ResourceRoleCreate& role) const {
  Call call = Call::in_scope(routes::create_resource_role, {resource});
  call.body = Codec<ResourceRoleCreate>::write(role);
  return api_->read<ResourceRoleRead>(call);
}

ResourceRoleRead ResourceRolesService::update(std::string_view resource, std::string_view role,
                                              const ResourceRoleUpdate& changes) const {
  Call call = Call::in_scope(routes::update_resource_role, {resource, role});
  call.body = Codec<ResourceRoleUpdate>::write(changes);
  return api_->read<ResourceRoleRead>(call);
}

void ResourceRolesService::remove(std::string_view resource, std::string_view role) const {
  api_->run(Call::in_scope(routes::delete_resource_role, {resource, role}));
}

std::vector<ResourceRoleRead> ResourceRolesService::ancestors(std::string_view resource,
                                                              std::string_view role) const {
  return detail::read_related_roles<ResourceRoleRead>(
      *api_, Call::in_scope(routes::get_resource_role_ancestors, {resource, role}));
}

std::vector<ResourceRoleRead> ResourceRolesService::descendants(std::string_view resource,
                                                                std::string_view role) const {
  return detail::read_related_roles<ResourceRoleRead>(
      *api_, Call::in_scope(routes::get_resource_role_descendants, {resource, role}));
}

ResourceRoleRead ResourceRolesService::assign_permissions(
    std::string_view resource, std::string_view role,
    const std::vector<std::string>& permissions) const {
  return api_->read<ResourceRoleRead>(
      permissions_call(routes::assign_permissions_to_resource_role, resource, role, permissions));
}

ResourceRoleRead ResourceRolesService::remove_permissions(
    std::string_view resource, std::string_view role,
    const std::vector<std::string>& permissions) const {
  return api_->read<ResourceRoleRead>(
      permissions_call(routes::remove_permissions_from_resource_role, resource, role, permissions));
}

DerivedRoleRuleRead ResourceRolesService::create_role_derivation(
    std::string_view resource, std::string_view role, const DerivedRoleRuleCreate& rule) const {
  Call call = Call::in_scope(routes::create_implicit_grant, {resource, role});
  call.body = Codec<DerivedRoleRuleCreate>::write(rule);
  return api_->read<DerivedRoleRuleRead>(call);
}

void ResourceRolesService::delete_role_derivation(std::string_view resource, std::string_view role,
                                                  const DerivedRoleRuleDelete& rule) const {
  Call call = Call::in_scope(routes::delete_implicit_grant, {resource, role});
  call.body = Codec<DerivedRoleRuleDelete>::write(rule);
  api_->run(call);
}

RoleDerivationSettings ResourceRolesService::update_role_derivation_conditions(
    std::string_view resource, std::string_view role,
    const RoleDerivationSettings& conditions) const {
  Call call = Call::in_scope(routes::update_implicit_grants_conditions, {resource, role});
  call.body = Codec<RoleDerivationSettings>::write(conditions);
  return api_->read<RoleDerivationSettings>(call);
}

}  // namespace permit
