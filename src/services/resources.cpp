#include <permit/services/resources.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const ResourceListOptions& options) {
  Call call = Call::in_scope(routes::list_resources);
  call.query.add_attributes(options.attributes)
      .add_flag("include_built_in", options.include_built_in)
      .add_flag("include_total_count", options.include_total_count)
      .add_key("search", options.search);
  return call;
}

}  // namespace

Page<ResourceRead> ResourcesService::list(const ResourceListOptions& options) const {
  api_->require_open();
  return api_->list<ResourceRead>(list_call(options), detail::paging(options));
}

Paged<ResourceRead> ResourcesService::all(const ResourceListOptions& options) const {
  api_->require_open();
  return api_->all<ResourceRead>(list_call(options), detail::paging(options));
}

ResourceRead ResourcesService::get(std::string_view resource) const {
  return api_->read<ResourceRead>(Call::in_scope(routes::get_resource, {resource}));
}

ResourceRead ResourcesService::create(const ResourceCreate& resource) const {
  Call call = Call::in_scope(routes::create_resource);
  call.body = Codec<ResourceCreate>::write(resource);
  return api_->read<ResourceRead>(call);
}

ResourceRead ResourcesService::update(std::string_view resource,
                                      const ResourceUpdate& changes) const {
  Call call = Call::in_scope(routes::update_resource, {resource});
  call.body = Codec<ResourceUpdate>::write(changes);
  return api_->read<ResourceRead>(call);
}

ResourceRead ResourcesService::replace(std::string_view resource,
                                       const ResourceReplace& replacement) const {
  Call call = Call::in_scope(routes::replace_resource, {resource});
  call.body = Codec<ResourceReplace>::write(replacement);
  return api_->read<ResourceRead>(call);
}

void ResourcesService::remove(std::string_view resource) const {
  api_->run(Call::in_scope(routes::delete_resource, {resource}));
}

}  // namespace permit
