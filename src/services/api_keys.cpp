#include <permit/services/api_keys.h>

#include <stdexcept>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const ApiKeyListOptions& options) {
  Call call = Call::to_api(routes::list_api_keys);
  if (options.object_type) call.query.add_key("object_type", options.object_type->value());
  call.query.add_key("proj_id", options.project_id);
  return call;
}

}  // namespace

Page<ApiKeyRead> ApiKeysService::list(const ApiKeyListOptions& options) const {
  api_->require_open();
  return api_->list<ApiKeyRead>(list_call(options), detail::paging(options));
}

Paged<ApiKeyRead> ApiKeysService::all(const ApiKeyListOptions& options) const {
  api_->require_open();
  return api_->all<ApiKeyRead>(list_call(options), detail::paging(options));
}

ApiKeyRead ApiKeysService::get(std::string_view api_key_id) const {
  api_->require_open();
  if (api_key_id == "scope") {
    throw std::invalid_argument(
        "get_api_key: api_key_id is scope, which the API reads as Client::get_scope. Use the ID "
        "of an API key");
  }
  return api_->read<ApiKeyRead>(Call::to_api(routes::get_api_key, {api_key_id}));
}

ApiKeyRead ApiKeysService::get_environment_key(std::string_view project,
                                               std::string_view environment) const {
  return api_->read<ApiKeyRead>(
      Call::to_api(routes::get_environment_api_key, {project, environment}));
}

ApiKeyRead ApiKeysService::create(const ApiKeyCreate& api_key) const {
  Call call = Call::to_api(routes::create_api_key);
  call.body = Codec<ApiKeyCreate>::write(api_key);
  return api_->read<ApiKeyRead>(call);
}

void ApiKeysService::remove(std::string_view api_key_id) const {
  api_->run(Call::to_api(routes::delete_api_key, {api_key_id}));
}

ApiKeyRead ApiKeysService::rotate_secret(std::string_view api_key_id) const {
  return api_->read<ApiKeyRead>(Call::to_api(routes::rotate_api_key, {api_key_id}));
}

}  // namespace permit
