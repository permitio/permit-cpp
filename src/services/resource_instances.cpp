#include <permit/services/resource_instances.h>

#include <stdexcept>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

Call list_call(const Route& route, const ResourceInstanceListOptions& options) {
  Call call = Call::fact(route);
  call.query.add_key("resource", options.resource)
      .add_keys("search", options.search)
      .add_key("tenant", options.tenant);
  return call;
}

}  // namespace

Page<ResourceInstanceRead> ResourceInstancesService::list(
    const ResourceInstanceListOptions& options) const {
  api_->require_open();
  return api_->list<ResourceInstanceRead>(list_call(routes::list_resource_instances, options),
                                          detail::paging(options));
}

Paged<ResourceInstanceRead> ResourceInstancesService::all(
    const ResourceInstanceListOptions& options) const {
  api_->require_open();
  return api_->all<ResourceInstanceRead>(list_call(routes::list_resource_instances, options),
                                         detail::paging(options));
}

Page<ResourceInstanceDetailedRead> ResourceInstancesService::list_detailed(
    const ResourceInstanceListOptions& options) const {
  api_->require_open();
  return api_->list<ResourceInstanceDetailedRead>(
      list_call(routes::list_resource_instances_detailed, options), detail::paging(options));
}

Paged<ResourceInstanceDetailedRead> ResourceInstancesService::all_detailed(
    const ResourceInstanceListOptions& options) const {
  api_->require_open();
  return api_->all<ResourceInstanceDetailedRead>(
      list_call(routes::list_resource_instances_detailed, options), detail::paging(options));
}

ResourceInstanceRead ResourceInstancesService::get(std::string_view instance) const {
  api_->require_open();
  if (instance == "detailed") {
    throw std::invalid_argument(
        "get_resource_instance: instance_id is detailed, which the API reads as list_detailed. "
        "Name the instance with its resource, such as document:detailed, or use its ID");
  }
  return api_->read<ResourceInstanceRead>(Call::fact(routes::get_resource_instance, {instance}));
}

ResourceInstanceRead ResourceInstancesService::create(
    const ResourceInstanceCreate& instance) const {
  Call call = Call::fact(routes::create_resource_instance);
  call.body = Codec<ResourceInstanceCreate>::write(instance);
  return api_->read<ResourceInstanceRead>(call);
}

ResourceInstanceRead ResourceInstancesService::update(std::string_view instance,
                                                      const ResourceInstanceUpdate& changes) const {
  Call call = Call::fact(routes::update_resource_instance, {instance});
  call.body = Codec<ResourceInstanceUpdate>::write(changes);
  return api_->read<ResourceInstanceRead>(call);
}

void ResourceInstancesService::remove(std::string_view instance) const {
  api_->run(Call::fact(routes::delete_resource_instance, {instance}));
}

void ResourceInstancesService::bulk_replace(
    const std::vector<ResourceInstanceCreate>& instances) const {
  Call call = Call::fact(routes::bulk_replace_resource_instances);
  call.body =
      JsonObject{{"operations", Codec<std::vector<ResourceInstanceCreate>>::write(instances)}};
  api_->run(call);
}

void ResourceInstancesService::bulk_delete(const std::vector<std::string>& instances) const {
  Call call = Call::fact(routes::bulk_delete_resource_instances);
  call.body = JsonObject{{"idents", Codec<std::vector<std::string>>::write(instances)}};
  api_->run(call);
}

ResourceInstancesService ResourceInstancesService::wait_for_sync(const SyncWait& wait) const {
  return ResourceInstancesService(api_->with_wait(wait));
}

}  // namespace permit
