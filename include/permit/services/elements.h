#ifndef PERMIT_SERVICES_ELEMENTS_H
#define PERMIT_SERVICES_ELEMENTS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// Permit Elements, the embedded user interfaces.
///
/// ElementsService::login_as uses the API key. The other methods act as the logged-in user: they
/// send the token of that user in place of the API key, and the client does not keep it. If they
/// fail with an unauthorized error, the token is not valid or no longer valid, so log the user in
/// again.
class ElementsService {
 private:
  friend class Client;
  explicit ElementsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ELEMENTS_H
