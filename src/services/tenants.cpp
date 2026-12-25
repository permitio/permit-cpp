#include <permit/services/tenants.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const TenantListOptions& options) {
  Call call = Call::fact(routes::list_tenants);
  call.query.add_attributes(options.attributes)
      .add_flag("include_total_count", options.include_total_count)
      .add_key("search", options.search);
  return call;
}

Call list_users_call(std::string_view tenant, const TenantUserListOptions& options) {
  Call call = Call::fact(routes::list_tenant_users, {tenant});
  // An empty role is a filter: it lists the users without a role.
  call.query.add_flag("include_resource_instance_roles", options.include_resource_instance_roles)
      .add("role", options.role)
      .add_key("search", options.search);
  return call;
}

}  // namespace

Page<TenantRead> TenantsService::list(const TenantListOptions& options) const {
  api_->require_open();
  return api_->list<TenantRead>(list_call(options), detail::paging(options));
}

Paged<TenantRead> TenantsService::all(const TenantListOptions& options) const {
  api_->require_open();
  return api_->all<TenantRead>(list_call(options), detail::paging(options));
}

TenantRead TenantsService::get(std::string_view tenant) const {
  return api_->read<TenantRead>(Call::fact(routes::get_tenant, {tenant}));
}

TenantRead TenantsService::create(const TenantCreate& tenant) const {
  Call call = Call::fact(routes::create_tenant);
  call.body = Codec<TenantCreate>::write(tenant);
  return api_->read<TenantRead>(call);
}

TenantRead TenantsService::update(std::string_view tenant, const TenantUpdate& changes) const {
  Call call = Call::fact(routes::update_tenant, {tenant});
  call.body = Codec<TenantUpdate>::write(changes);
  return api_->read<TenantRead>(call);
}

void TenantsService::remove(std::string_view tenant) const {
  api_->run(Call::fact(routes::delete_tenant, {tenant}));
}

Page<UserRead> TenantsService::list_tenant_users(std::string_view tenant,
                                                 const TenantUserListOptions& options) const {
  api_->require_open();
  return api_->list<UserRead>(list_users_call(tenant, options), detail::paging(options));
}

Paged<UserRead> TenantsService::all_tenant_users(std::string_view tenant,
                                                 const TenantUserListOptions& options) const {
  api_->require_open();
  return api_->all<UserRead>(list_users_call(tenant, options), detail::paging(options));
}

UserRead TenantsService::add_user(std::string_view tenant, const UserCreate& user) const {
  api_->require_open();
  Call call = Call::fact(routes::add_user_to_tenant, {tenant});
  call.body = Codec<UserCreate>::write(user);
  return api_->read<UserRead>(call);
}

void TenantsService::remove_user(std::string_view tenant, std::string_view user) const {
  api_->run(Call::fact(routes::delete_tenant_user, {tenant, user}));
}

void TenantsService::bulk_create(const std::vector<TenantCreate>& tenants) const {
  Call call = Call::fact(routes::bulk_create_tenants);
  call.body = JsonObject{{"operations", Codec<std::vector<TenantCreate>>::write(tenants)}};
  api_->run(call);
}

void TenantsService::bulk_delete(const std::vector<std::string>& tenants) const {
  Call call = Call::fact(routes::bulk_delete_tenants);
  call.body = JsonObject{{"idents", Codec<std::vector<std::string>>::write(tenants)}};
  api_->run(call);
}

TenantsService TenantsService::wait_for_sync(const SyncWait& wait) const {
  return TenantsService(api_->with_wait(wait));
}

}  // namespace permit
