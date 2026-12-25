#ifndef PERMIT_SERVICES_PROXY_CONFIGS_H
#define PERMIT_SERVICES_PROXY_CONFIGS_H

#include <memory>
#include <utility>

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
class ProxyConfigsService {
 private:
  friend class Client;
  explicit ProxyConfigsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PROXY_CONFIGS_H
