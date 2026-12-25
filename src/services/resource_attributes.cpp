#include <permit/services/resource_attributes.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

Page<ResourceAttributeRead> ResourceAttributesService::list(std::string_view resource,
                                                            const ListOptions& options) const {
  return api_->list<ResourceAttributeRead>(
      Call::in_scope(routes::list_resource_attributes, {resource}), options);
}

Paged<ResourceAttributeRead> ResourceAttributesService::all(std::string_view resource,
                                                            const ListOptions& options) const {
  return api_->all<ResourceAttributeRead>(
      Call::in_scope(routes::list_resource_attributes, {resource}), options);
}

ResourceAttributeRead ResourceAttributesService::get(std::string_view resource,
                                                     std::string_view attribute) const {
  return api_->read<ResourceAttributeRead>(
      Call::in_scope(routes::get_resource_attribute, {resource, attribute}));
}

ResourceAttributeRead ResourceAttributesService::create(
    std::string_view resource, const ResourceAttributeCreate& attribute) const {
  Call call = Call::in_scope(routes::create_resource_attribute, {resource});
  call.body = Codec<ResourceAttributeCreate>::write(attribute);
  return api_->read<ResourceAttributeRead>(call);
}

ResourceAttributeRead ResourceAttributesService::update(
    std::string_view resource, std::string_view attribute,
    const ResourceAttributeUpdate& changes) const {
  Call call = Call::in_scope(routes::update_resource_attribute, {resource, attribute});
  call.body = Codec<ResourceAttributeUpdate>::write(changes);
  return api_->read<ResourceAttributeRead>(call);
}

void ResourceAttributesService::remove(std::string_view resource,
                                       std::string_view attribute) const {
  api_->run(Call::in_scope(routes::delete_resource_attribute, {resource, attribute}));
}

}  // namespace permit
