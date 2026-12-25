#include <permit/client.h>

#include <memory>
#include <string>
#include <utility>

#include "checks/decisions.h"
#include "client/caller.h"
#include "client/client_state.h"
#include "generated/routes.h"
#include "json/text.h"

namespace permit {
namespace {

using detail::Call;
using detail::Caller;
using detail::Questions;
namespace routes = detail::routes;

/// Names the tenant for a proxy in front of several PDPs, if a header can hold its key. The PDP
/// does not read it.
void add_tenant_header(Call& call, std::string_view tenant) {
  if (detail::is_one_word(tenant)) call.headers.emplace_back("X-Tenant-ID", tenant);
}

/// Sends one bulk check. `bodies` has the body of each check.
std::vector<Decision> check_all(const Caller& caller, JsonArray bodies) {
  const std::size_t checks = bodies.size();
  if (checks == 0) return {};
  Call call = Call::to_pdp(routes::bulk_check);
  call.body = std::move(bodies);
  const detail::Reply reply = caller.send(call, caller.deadline(call));
  return caller.decode_with(
      call, reply, [checks](const Json& json) { return detail::read_decisions(json, checks); });
}

Call list_call(const LocalRoleAssignmentListOptions& options) {
  Call call = Call::to_pdp(routes::get_local_role_assignments);
  call.query.add_key("user", options.user)
      .add_key("role", options.role)
      .add_key("tenant", options.tenant)
      .add_key("resource", options.resource)
      .add_key("resource_instance", options.resource_instance);
  return call;
}

}  // namespace

bool Client::check(const User& user, std::string_view action, const Resource& resource,
                   const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::check);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.check(user, action, resource, context);
  add_tenant_header(call, questions.tenant_of(resource));
  return caller->read<Decision>(call).allowed;
}

std::vector<Decision> Client::bulk_check(const std::vector<CheckRequest>& checks) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  const Questions questions(routes::bulk_check.operation, state_->settings());
  JsonArray bodies;
  bodies.reserve(checks.size());
  for (const CheckRequest& check : checks) {
    bodies.emplace_back(questions.check(check.user, check.action, check.resource, check.context));
  }
  return check_all(*caller, std::move(bodies));
}

void Client::require_open() const { state_->caller()->require_open(); }

std::vector<Decision> Client::check_each(const User& user, std::string_view action,
                                         const std::vector<Resource>& resources,
                                         const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  const Questions questions(routes::bulk_check.operation, state_->settings());
  questions.require_user_and_action(user, action);
  JsonArray bodies;
  bodies.reserve(resources.size());
  for (const Resource& resource : resources) {
    bodies.emplace_back(questions.check(user, action, resource, context));
  }
  return check_all(*caller, std::move(bodies));
}

std::vector<TenantDetails> Client::check_in_all_tenants(const User& user, std::string_view action,
                                                        const Resource& resource,
                                                        const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::check_in_all_tenants);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.check_in_all_tenants(user, action, resource, context);
  const detail::Reply reply = caller->send(call, caller->deadline(call));
  return caller->decode_with(call, reply, &detail::read_allowed_tenants);
}

bool Client::check_url(const User& user, std::string_view http_method, std::string_view url,
                       std::string_view tenant, const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::check_url);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.check_url(user, http_method, url, tenant, context);
  add_tenant_header(call, tenant);
  return caller->read<Decision>(call).allowed;
}

std::vector<TenantDetails> Client::get_user_tenants(const User& user,
                                                    const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::get_user_tenants);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.get_user_tenants(user, context);
  return caller->read<std::vector<TenantDetails>>(call);
}

std::map<std::string, ObjectPermissions> Client::get_user_permissions(
    const UserPermissionsQuery& query) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::get_user_permissions);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.get_user_permissions(query);
  return caller->read<std::map<std::string, ObjectPermissions>>(call);
}

AuthorizedUsers Client::get_authorized_users(std::string_view action, const Resource& resource,
                                             const JsonObject& context) const {
  const std::shared_ptr<const Caller> caller = state_->caller();
  caller->require_open();
  Call call = Call::to_pdp(routes::get_authorized_users);
  const Questions questions(call.route.operation, state_->settings());
  call.body = questions.get_authorized_users(action, resource, context);
  return caller->read<AuthorizedUsers>(call);
}

Page<LocalRoleAssignment> Client::get_local_role_assignments(
    const LocalRoleAssignmentListOptions& options) const {
  require_open();
  return state_->caller()->list<LocalRoleAssignment>(list_call(options), detail::paging(options));
}

Paged<LocalRoleAssignment> Client::get_all_local_role_assignments(
    const LocalRoleAssignmentListOptions& options) const {
  require_open();
  return state_->caller()->all<LocalRoleAssignment>(list_call(options), detail::paging(options));
}

}  // namespace permit
