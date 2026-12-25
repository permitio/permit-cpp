#include <permit/services/condition_sets.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const ConditionSetListOptions& options) {
  Call call = Call::in_scope(routes::list_condition_sets);
  call.query.add_flag("include_total_count", options.include_total_count)
      .add("search", options.search);
  if (options.type) call.query.add("type", options.type->value());
  return call;
}

}  // namespace

Page<ConditionSetRead> ConditionSetsService::list(const ConditionSetListOptions& options) const {
  api_->require_open();
  return api_->list<ConditionSetRead>(list_call(options), detail::paging(options));
}

Paged<ConditionSetRead> ConditionSetsService::all(const ConditionSetListOptions& options) const {
  api_->require_open();
  return api_->all<ConditionSetRead>(list_call(options), detail::paging(options));
}

ConditionSetRead ConditionSetsService::get(std::string_view condition_set) const {
  return api_->read<ConditionSetRead>(Call::in_scope(routes::get_condition_set, {condition_set}));
}

ConditionSetRead ConditionSetsService::create(const ConditionSetCreate& condition_set) const {
  Call call = Call::in_scope(routes::create_condition_set);
  call.body = Codec<ConditionSetCreate>::write(condition_set);
  return api_->read<ConditionSetRead>(call);
}

ConditionSetRead ConditionSetsService::update(std::string_view condition_set,
                                              const ConditionSetUpdate& changes) const {
  Call call = Call::in_scope(routes::update_condition_set, {condition_set});
  call.body = Codec<ConditionSetUpdate>::write(changes);
  return api_->read<ConditionSetRead>(call);
}

void ConditionSetsService::remove(std::string_view condition_set) const {
  api_->run(Call::in_scope(routes::delete_condition_set, {condition_set}));
}

std::vector<ConditionSetRead> ConditionSetsService::ancestors(
    std::string_view condition_set) const {
  return api_->read<std::vector<ConditionSetRead>>(
      Call::in_scope(routes::get_condition_set_ancestors, {condition_set}));
}

std::vector<ConditionSetRead> ConditionSetsService::descendants(
    std::string_view condition_set) const {
  return api_->read<std::vector<ConditionSetRead>>(
      Call::in_scope(routes::get_condition_set_descendants, {condition_set}));
}

}  // namespace permit
