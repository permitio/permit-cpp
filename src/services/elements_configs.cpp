#include <permit/services/elements_configs.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

/// Adds a body whose webhook no error may show. The URL can hold a credential too.
template <class Config>
Call with_config(Call call, const Config& config) {
  call.body = Codec<Config>::write(config);
  if (const auto& webhook = config.webhook.value()) {
    call.secrets.emplace_back(webhook->url);
    if (const auto& token = webhook->bearer_token.value()) call.secrets.push_back(*token);
  }
  return call;
}

}  // namespace

Page<ElementsConfigRead> ElementsConfigsService::list(const ListOptions& options) const {
  return api_->list<ElementsConfigRead>(Call::in_scope(routes::list_elements_configs), options);
}

Paged<ElementsConfigRead> ElementsConfigsService::all(const ListOptions& options) const {
  return api_->all<ElementsConfigRead>(Call::in_scope(routes::list_elements_configs), options);
}

ElementsConfigRead ElementsConfigsService::get(std::string_view config) const {
  return api_->read<ElementsConfigRead>(Call::in_scope(routes::get_elements_config, {config}));
}

ElementsConfigRead ElementsConfigsService::create(const ElementsConfigCreate& config) const {
  return api_->read<ElementsConfigRead>(
      with_config(Call::in_scope(routes::create_elements_config), config));
}

ElementsConfigRead ElementsConfigsService::update(std::string_view config,
                                                  const ElementsConfigUpdate& changes) const {
  return api_->read<ElementsConfigRead>(
      with_config(Call::in_scope(routes::update_elements_config, {config}), changes));
}

void ElementsConfigsService::remove(std::string_view config) const {
  api_->run(Call::in_scope(routes::delete_elements_config, {config}));
}

}  // namespace permit
