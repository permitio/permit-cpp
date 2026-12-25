#include <permit/services/policy_guards.h>

#include <stdexcept>
#include <string>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

/// Asks the API to wait for the task of the call. Without a wait it replies at once.
void wait_for_task(Call& call, std::chrono::milliseconds wait) {
  using std::chrono::seconds;
  if (wait < seconds(0) || wait > seconds(60)) {
    throw std::invalid_argument(std::string(call.route.operation) +
                                ": wait is not between 0 and 60 seconds");
  }
  if (wait == seconds(0)) return;
  call.query.add("wait", detail::seconds_text(wait));
  call.server_wait = wait;
}

}  // namespace

Page<PolicyGuardScopeRead> PolicyGuardsService::list_scopes(const ListOptions& options) const {
  return api_->list<PolicyGuardScopeRead>(Call::to_api(routes::list_policy_guard_scopes), options);
}

Paged<PolicyGuardScopeRead> PolicyGuardsService::all_scopes(const ListOptions& options) const {
  return api_->all<PolicyGuardScopeRead>(Call::to_api(routes::list_policy_guard_scopes), options);
}

PolicyGuardScopeRead PolicyGuardsService::get_scope(std::string_view scope) const {
  return api_->read<PolicyGuardScopeRead>(Call::to_api(routes::get_policy_guard_scope, {scope}));
}

PolicyGuardScopeRead PolicyGuardsService::create_scope(const PolicyGuardScopeCreate& scope) const {
  Call call = Call::to_api(routes::create_policy_guard_scope);
  call.body = Codec<PolicyGuardScopeCreate>::write(scope);
  return api_->read<PolicyGuardScopeRead>(call);
}

void PolicyGuardsService::delete_scope(std::string_view scope) const {
  api_->run(Call::to_api(routes::delete_policy_guard_scope, {scope}));
}

TaskResultPolicyGuardScopeRead PolicyGuardsService::associate_project(
    std::string_view scope, const PolicyGuardScopeAssociate& project,
    std::chrono::milliseconds wait) const {
  api_->require_open();
  Call call = Call::to_api(routes::associate_policy_guard_scope, {scope});
  call.body = Codec<PolicyGuardScopeAssociate>::write(project);
  wait_for_task(call, wait);
  return api_->read<TaskResultPolicyGuardScopeRead>(call);
}

void PolicyGuardsService::disassociate_project(std::string_view scope,
                                               const PolicyGuardScopeAssociate& project) const {
  Call call = Call::to_api(routes::disassociate_policy_guard_scope, {scope});
  call.body = Codec<PolicyGuardScopeAssociate>::write(project);
  api_->run(call);
}

Page<PolicyGuardRuleRead> PolicyGuardsService::list_rules(std::string_view scope,
                                                          const ListOptions& options) const {
  return api_->list<PolicyGuardRuleRead>(Call::to_api(routes::list_policy_guard_rules, {scope}),
                                         options);
}

Paged<PolicyGuardRuleRead> PolicyGuardsService::all_rules(std::string_view scope,
                                                          const ListOptions& options) const {
  return api_->all<PolicyGuardRuleRead>(Call::to_api(routes::list_policy_guard_rules, {scope}),
                                        options);
}

TaskResultPolicyGuardScopeRead PolicyGuardsService::create_rule(
    std::string_view scope, const PolicyGuardRuleCreate& rule,
    std::chrono::milliseconds wait) const {
  api_->require_open();
  Call call = Call::to_api(routes::create_policy_guard_rule, {scope});
  call.body = Codec<PolicyGuardRuleCreate>::write(rule);
  wait_for_task(call, wait);
  return api_->read<TaskResultPolicyGuardScopeRead>(call);
}

void PolicyGuardsService::delete_rule(std::string_view scope,
                                      const PolicyGuardRuleItem& rule) const {
  Call call = Call::to_api(routes::delete_policy_guard_rule, {scope});
  call.body = Codec<PolicyGuardRuleItem>::write(rule);
  api_->run(call);
}

}  // namespace permit
