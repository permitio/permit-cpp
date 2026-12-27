#include <permit/services/user_attributes.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

Page<ResourceAttributeRead> UserAttributesService::list(const ListOptions& options) const {
  return api_->list<ResourceAttributeRead>(Call::in_scope(routes::list_user_attributes), options);
}

Paged<ResourceAttributeRead> UserAttributesService::all(const ListOptions& options) const {
  return api_->all<ResourceAttributeRead>(Call::in_scope(routes::list_user_attributes), options);
}

ResourceAttributeRead UserAttributesService::get(std::string_view attribute) const {
  return api_->read<ResourceAttributeRead>(Call::in_scope(routes::get_user_attribute, {attribute}));
}

ResourceAttributeRead UserAttributesService::create(
    const ResourceAttributeCreate& attribute) const {
  Call call = Call::in_scope(routes::create_user_attribute);
  call.body = Codec<ResourceAttributeCreate>::write(attribute);
  return api_->read<ResourceAttributeRead>(call);
}

ResourceAttributeRead UserAttributesService::update(std::string_view attribute,
                                                    const ResourceAttributeUpdate& changes) const {
  Call call = Call::in_scope(routes::update_user_attribute, {attribute});
  call.body = Codec<ResourceAttributeUpdate>::write(changes);
  return api_->read<ResourceAttributeRead>(call);
}

void UserAttributesService::remove(std::string_view attribute) const {
  api_->run(Call::in_scope(routes::delete_user_attribute, {attribute}));
}

}  // namespace permit
