#include <permit/services/tenants.h>

#include <string>
#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

TenantsService tenants(const Handle& handle) { return handle.waiting(handle.client().tenants()); }

TenantListOptions list_options(Arguments& args) {
  TenantListOptions options;
  args.paging(options);
  args.query("search", options.search);
  args.attributes(options.attributes);
  args.query("include_total_count", options.include_total_count);
  return options;
}

TenantUserListOptions user_list_options(Arguments& args) {
  TenantUserListOptions options;
  args.paging(options);
  args.query("search", options.search);
  args.query("role", options.role);
  args.query("include_resource_instance_roles", options.include_resource_instance_roles);
  return options;
}

}  // namespace

void add_tenants(Calls& calls) {
  calls.add_list(
      "tenants.list",
      [](const Handle& handle, Arguments& args) {
        return tenants(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return tenants(handle).all(list_options(args));
      });
  calls.add("tenants.get", [](const Handle& handle, Arguments& args) {
    return tenants(handle).get(args.path("tenant_id"));
  });
  calls.add("tenants.create", [](const Handle& handle, Arguments& args) {
    return tenants(handle).create(args.body<TenantCreate>());
  });
  calls.add("tenants.update", [](const Handle& handle, Arguments& args) {
    return tenants(handle).update(args.path("tenant_id"), args.body<TenantUpdate>());
  });
  calls.add("tenants.delete", [](const Handle& handle, Arguments& args) {
    tenants(handle).remove(args.path("tenant_id"));
  });
  calls.add_list(
      "tenants.listTenantUsers",
      [](const Handle& handle, Arguments& args) {
        return tenants(handle).list_tenant_users(args.path("tenant_id"), user_list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return tenants(handle).all_tenant_users(args.path("tenant_id"), user_list_options(args));
      });
  calls.add("tenants.addUser", [](const Handle& handle, Arguments& args) {
    return tenants(handle).add_user(args.path("tenant_id"), args.body<UserCreate>());
  });
  calls.add("tenants.removeUser", [](const Handle& handle, Arguments& args) {
    tenants(handle).remove_user(args.path("tenant_id"), args.path("user_id"));
  });
  calls.add("tenants.bulkCreate", [](const Handle& handle, Arguments& args) {
    tenants(handle).bulk_create(args.body<std::vector<TenantCreate>>());
  });
  calls.add("tenants.bulkDelete", [](const Handle& handle, Arguments& args) {
    tenants(handle).bulk_delete(args.body<std::vector<std::string>>());
  });
}

}  // namespace permit::test
