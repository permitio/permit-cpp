#include <permit/services/resource_actions.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(std::string_view resource, const ResourceActionListOptions& options) {
  Call call = Call::in_scope(routes::list_resource_actions, {resource});
  call.query.add_attributes(options.attributes);
  return call;
}

}  // namespace

Page<ResourceActionRead> ResourceActionsService::list(
    std::string_view resource, const ResourceActionListOptions& options) const {
  api_->require_open();
  return api_->list<ResourceActionRead>(list_call(resource, options), detail::paging(options));
}

Paged<ResourceActionRead> ResourceActionsService::all(
    std::string_view resource, const ResourceActionListOptions& options) const {
  api_->require_open();
  return api_->all<ResourceActionRead>(list_call(resource, options), detail::paging(options));
}

ResourceActionRead ResourceActionsService::get(std::string_view resource,
                                               std::string_view action) const {
  return api_->read<ResourceActionRead>(
      Call::in_scope(routes::get_resource_action, {resource, action}));
}

ResourceActionRead ResourceActionsService::create(std::string_view resource,
                                                  const ResourceActionCreate& action) const {
  Call call = Call::in_scope(routes::create_resource_action, {resource});
  call.body = Codec<ResourceActionCreate>::write(action);
  return api_->read<ResourceActionRead>(call);
}

ResourceActionRead ResourceActionsService::update(std::string_view resource,
                                                  std::string_view action,
                                                  const ResourceActionUpdate& changes) const {
  Call call = Call::in_scope(routes::update_resource_action, {resource, action});
  call.body = Codec<ResourceActionUpdate>::write(changes);
  return api_->read<ResourceActionRead>(call);
}

void ResourceActionsService::remove(std::string_view resource, std::string_view action) const {
  api_->run(Call::in_scope(routes::delete_resource_action, {resource, action}));
}

}  // namespace permit
