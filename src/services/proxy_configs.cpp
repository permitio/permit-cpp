#include <permit/services/proxy_configs.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "json/text.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::is_blank;
namespace routes = detail::routes;

std::string base64(std::string_view bytes) {
  constexpr std::string_view digits =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string text;
  for (std::size_t start = 0; start < bytes.size(); start += 3) {
    const std::string_view group = bytes.substr(start, 3);
    std::uint32_t bits = 0;
    for (std::size_t at = 0; at < 3; ++at) {
      bits = (bits << 8U) | (at < group.size() ? static_cast<unsigned char>(group[at]) : 0U);
    }
    for (std::size_t at = 0; at < 4; ++at) {
      text += at <= group.size() ? digits[(bits >> (18U - (6U * at))) & 0x3FU] : '=';
    }
  }
  return text;
}

/// Throws if the proxy would have no credential to send. A user name or a password alone is one.
void require_credential(std::string_view operation, const ProxyConfigSecret& secret) {
  const auto refuse = [&](std::string_view problem) {
    throw std::invalid_argument(
        std::string(operation)
            .append(": the secret ")
            .append(problem)
            .append(". For a proxy config without a credential, assign nullptr to secret and "
                    "auth_mechanism"));
  };
  if (const auto& headers = secret.header_values()) {
    if (headers->empty()) refuse("has no headers");
    for (const auto& [name, value] : *headers) {
      if (is_blank(value.reveal())) refuse("has a header with a blank value");
    }
  }
  if (!secret.text()) return;
  std::string text = secret.text()->reveal();
  const std::size_t colon = text.find(':');
  if (colon != std::string::npos) text.erase(colon, 1);
  if (is_blank(text)) refuse("is blank");
}

/// Adds each form of the credential that a reply could repeat.
void add_secrets(Call& call, const ProxyConfigSecret& secret) {
  if (const auto& headers = secret.header_values()) {
    for (const auto& [name, value] : *headers) call.secrets.push_back(value);
  }
  if (!secret.text()) return;
  call.secrets.push_back(*secret.text());
  // A text that was read does not say what it is, so any text with a colon counts as a user name
  // and a password. The proxy sends the Base64 text of these.
  const std::string& text = secret.text()->reveal();
  const std::size_t colon = text.find(':');
  if (colon == std::string::npos) return;
  const std::string password = text.substr(colon + 1);
  // Some services take a key as the user name, without a password.
  call.secrets.emplace_back(is_blank(password) ? text.substr(0, colon) : password);
  call.secrets.emplace_back(base64(text));
}

/// Throws if the secret needs another mechanism than the one that is set. One that this version
/// does not know is sent as it is, because the API can know more.
void require_mechanism(std::string_view operation, const ClearableField<AuthMechanism>& given,
                       const AuthMechanism& needed) {
  if (given.value() && (*given.value() == needed || !given.value()->is_known())) return;
  std::string message(operation);
  message.append(": the secret needs the auth_mechanism ").append(needed.value());
  throw std::invalid_argument(message.append(". Leave auth_mechanism out"));
}

/// Adds the body with the mechanism of its secret, and what no error may show.
template <class Config>
Call with_config(Call call, Config config) {
  if (const auto& secret = config.secret.value()) {
    require_credential(call.route.operation, *secret);
    add_secrets(call, *secret);
    if (const auto& needed = secret->mechanism()) {
      if (!config.auth_mechanism.is_set()) config.auth_mechanism = *needed;
      require_mechanism(call.route.operation, config.auth_mechanism, *needed);
    }
  }
  // The headers that a rule compares can hold a credential too.
  if (const auto& rules = config.mapping_rules.value()) {
    for (const auto& rule : *rules) {
      if (!rule.headers.value()) continue;
      for (const auto& [name, value] : *rule.headers.value()) {
        call.possible_secrets.push_back(value);
      }
    }
  }
  call.body = Codec<Config>::write(config);
  return call;
}

/// Refuses a text that was read and can be a password. Without a mechanism, the API takes any text
/// for a bearer token.
void require_clear_secret(const ProxyConfigCreate& config) {
  const std::optional<ProxyConfigSecret>& secret = config.secret.value();
  if (!secret || secret->mechanism() || !secret->text() || config.auth_mechanism.is_set()) return;
  if (secret->text()->reveal().find(':') == std::string::npos) return;
  throw std::invalid_argument(
      "create_proxy_config: the secret was read from a proxy config, and can be a bearer token, or "
      "a user name and a password. Also set the auth_mechanism of that proxy config");
}

}  // namespace

Page<ProxyConfigRead> ProxyConfigsService::list(const ListOptions& options) const {
  return api_->list<ProxyConfigRead>(Call::in_scope(routes::list_proxy_configs), options);
}

Paged<ProxyConfigRead> ProxyConfigsService::all(const ListOptions& options) const {
  return api_->all<ProxyConfigRead>(Call::in_scope(routes::list_proxy_configs), options);
}

ProxyConfigRead ProxyConfigsService::get(std::string_view proxy_config) const {
  return api_->read<ProxyConfigRead>(Call::in_scope(routes::get_proxy_config, {proxy_config}));
}

ProxyConfigRead ProxyConfigsService::create(const ProxyConfigCreate& proxy_config) const {
  api_->require_open();
  require_clear_secret(proxy_config);
  return api_->read<ProxyConfigRead>(
      with_config(Call::in_scope(routes::create_proxy_config), proxy_config));
}

ProxyConfigRead ProxyConfigsService::update(std::string_view proxy_config,
                                            const ProxyConfigUpdate& changes) const {
  api_->require_open();
  return api_->read<ProxyConfigRead>(
      with_config(Call::in_scope(routes::update_proxy_config, {proxy_config}), changes));
}

void ProxyConfigsService::remove(std::string_view proxy_config) const {
  api_->run(Call::in_scope(routes::delete_proxy_config, {proxy_config}));
}

}  // namespace permit
