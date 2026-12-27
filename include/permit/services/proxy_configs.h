#ifndef PERMIT_SERVICES_PROXY_CONFIGS_H
#define PERMIT_SERVICES_PROXY_CONFIGS_H

#include <memory>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The proxy configs of an environment. A proxy config has the credential that the Permit proxy
/// adds to the requests it sends on to a backend service, and the rules that map a request to a
/// resource and an action.
///
/// The credential is a value that does not print. If the API key of the client cannot change proxy
/// configs, the API gives the text `********` in place of the credential.
///
/// A method that acts on one proxy config takes its key or ID. It throws std::invalid_argument, and
/// sends nothing, for a text that cannot be one, such as a blank text or one with a slash.
class ProxyConfigsService {
 public:
  /// Returns one page of the proxy configs. `options` says which page to read, and how many items
  /// it has.
  [[nodiscard]] Page<ProxyConfigRead> list(const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<ProxyConfigRead> all(const ListOptions& options = {}) const;

  /// Returns a proxy config. Throws NotFoundError if there is no such proxy config.
  [[nodiscard]] ProxyConfigRead get(std::string_view proxy_config) const;

  /// Creates a proxy config, and returns it. The secret also gives it the `auth_mechanism`, so
  /// there is no need to set that. For a proxy config without a credential, assign `nullptr` to
  /// both.
  ///
  /// The API also creates the resources, actions and attributes that the mapping rules name and the
  /// environment does not have. update() does not.
  ///
  /// Throws std::invalid_argument if the secret is not set, or if it needs another `auth_mechanism`
  /// than the one that is set. It also throws if the secret is a text with a colon that was read
  /// from a proxy config, and the `auth_mechanism` is not set: the text can be a bearer token, or a
  /// user name and a password. And it throws if the secret is blank: a blank token, a blank user
  /// name with a blank password, no headers, or a header with a blank value.
  ///
  /// Throws ConflictError if there is a proxy config with the key. Throws ForbiddenError if the API
  /// key may not do this, or a policy guard protects the environment. Throws ValidationError if the
  /// API does not accept a value.
  ProxyConfigRead create(const ProxyConfigCreate& proxy_config) const;

  /// Changes a proxy config, and returns it after the change. Fields that are not set stay as they
  /// are. A new secret also changes the `auth_mechanism` to its own. To remove the credential,
  /// assign `nullptr` to both.
  ///
  /// A mapping rule replaces the rule with the same URL and HTTP method, or is added if there is
  /// none. A rule with `should_delete` removes that rule. The proxy config keeps its other rules.
  /// If it has several rules with the same URL and HTTP method, such as for different headers, an
  /// update with any mapping rule keeps only the last of them.
  ///
  /// Throws std::invalid_argument if the secret needs another `auth_mechanism` than the one that is
  /// set, or if it is blank, as for create(). Throws NotFoundError if there is no such proxy
  /// config. Throws ForbiddenError if the API key may not do this, or a policy guard protects the
  /// environment. Throws ValidationError if the API does not accept a value.
  ProxyConfigRead update(std::string_view proxy_config, const ProxyConfigUpdate& changes) const;

  /// Deletes a proxy config.
  ///
  /// Throws NotFoundError if there is no such proxy config, unless an earlier attempt of this call
  /// may have deleted it. Throws ForbiddenError if the API key may not do this, or a policy guard
  /// protects the environment.
  void remove(std::string_view proxy_config) const;

 private:
  friend class Client;
  explicit ProxyConfigsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PROXY_CONFIGS_H
