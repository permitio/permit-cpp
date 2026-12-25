#include <permit/services/resource_action_groups.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(std::string_view resource, const ResourceActionGroupListOptions& options) {
  Call call = Call::in_scope(routes::list_resource_action_groups, {resource});
  call.query.add_attributes(options.attributes);
  return call;
}

}  // namespace

Page<ResourceActionGroupRead> ResourceActionGroupsService::list(
    std::string_view resource, const ResourceActionGroupListOptions& options) const {
  api_->require_open();
  return api_->list<ResourceActionGroupRead>(list_call(resource, options), detail::paging(options));
}

Paged<ResourceActionGroupRead> ResourceActionGroupsService::all(
    std::string_view resource, const ResourceActionGroupListOptions& options) const {
  api_->require_open();
  return api_->all<ResourceActionGroupRead>(list_call(resource, options), detail::paging(options));
}

ResourceActionGroupRead ResourceActionGroupsService::get(std::string_view resource,
                                                         std::string_view action_group) const {
  return api_->read<ResourceActionGroupRead>(
      Call::in_scope(routes::get_resource_action_group, {resource, action_group}));
}

ResourceActionGroupRead ResourceActionGroupsService::create(
    std::string_view resource, const ResourceActionGroupCreate& action_group) const {
  Call call = Call::in_scope(routes::create_resource_action_group, {resource});
  call.body = Codec<ResourceActionGroupCreate>::write(action_group);
  return api_->read<ResourceActionGroupRead>(call);
}

ResourceActionGroupRead ResourceActionGroupsService::update(
    std::string_view resource, std::string_view action_group,
    const ResourceActionGroupUpdate& changes) const {
  Call call = Call::in_scope(routes::update_resource_action_group, {resource, action_group});
  call.body = Codec<ResourceActionGroupUpdate>::write(changes);
  return api_->read<ResourceActionGroupRead>(call);
}

void ResourceActionGroupsService::remove(std::string_view resource,
                                         std::string_view action_group) const {
  api_->run(Call::in_scope(routes::delete_resource_action_group, {resource, action_group}));
}

}  // namespace permit
