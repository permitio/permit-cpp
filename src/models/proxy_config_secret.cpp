#include <permit/proxy_config_secret.h>

#include <stdexcept>
#include <string_view>
#include <utility>

namespace permit {
namespace {

/// The API gives this in place of a credential, and keeps the stored one if it gets this.
constexpr std::string_view mask = "********";

}  // namespace

ProxyConfigSecret ProxyConfigSecret::bearer(std::string token) {
  const bool is_token = token != mask;
  ProxyConfigSecret secret = stored(std::move(token));
  if (is_token) secret.mechanism_ = AuthMechanism::bearer;
  return secret;
}

ProxyConfigSecret ProxyConfigSecret::basic(const std::string& username,
                                           const std::string& password) {
  if (username.find(':') != std::string::npos) {
    throw std::invalid_argument(
        "ProxyConfigSecret::basic: username holds a colon, which ends the user name");
  }
  std::string text = username;
  text.append(":").append(password);
  ProxyConfigSecret secret = stored(std::move(text));
  secret.mechanism_ = AuthMechanism::basic;
  return secret;
}

ProxyConfigSecret ProxyConfigSecret::headers(std::map<std::string, std::string> headers) {
  std::map<std::string, Secret> values;
  for (auto& [name, value] : headers) values.emplace(name, std::move(value));
  ProxyConfigSecret secret;
  secret.headers_ = std::move(values);
  secret.mechanism_ = AuthMechanism::headers;
  return secret;
}

ProxyConfigSecret ProxyConfigSecret::stored(std::string text) {
  ProxyConfigSecret secret;
  secret.text_ = Secret(std::move(text));
  return secret;
}

}  // namespace permit
