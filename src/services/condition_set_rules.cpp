#include <permit/services/condition_set_rules.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const ConditionSetRuleListOptions& options) {
  Call call = Call::in_scope(routes::list_set_permissions);
  call.query.add_key("permission", options.permission)
      .add_key("resource_set", options.resource_set)
      .add_key("user_set", options.user_set);
  return call;
}

}  // namespace

Page<ConditionSetRuleRead> ConditionSetRulesService::list(
    const ConditionSetRuleListOptions& options) const {
  api_->require_open();
  return api_->list<ConditionSetRuleRead>(list_call(options), detail::paging(options));
}

Paged<ConditionSetRuleRead> ConditionSetRulesService::all(
    const ConditionSetRuleListOptions& options) const {
  api_->require_open();
  return api_->all<ConditionSetRuleRead>(list_call(options), detail::paging(options));
}

std::vector<ConditionSetRuleRead> ConditionSetRulesService::create(
    const ConditionSetRuleCreate& rule) const {
  Call call = Call::in_scope(routes::assign_set_permissions);
  call.body = Codec<ConditionSetRuleCreate>::write(rule);
  return api_->read<std::vector<ConditionSetRuleRead>>(call);
}

void ConditionSetRulesService::remove(const ConditionSetRuleRemove& rule) const {
  Call call = Call::in_scope(routes::unassign_set_permissions);
  call.body = Codec<ConditionSetRuleRemove>::write(rule);
  api_->run(call);
}

}  // namespace permit
