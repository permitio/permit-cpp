#ifndef PERMIT_SERVICES_ACCESS_REQUESTS_H
#define PERMIT_SERVICES_ACCESS_REQUESTS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The requests of users for access. The client uses its API key, and each method acts as the user
/// that it takes: the one who asks in AccessRequestsService::create and
/// AccessRequestsService::cancel, and the reviewer in AccessRequestsService::approve and
/// AccessRequestsService::deny. The methods of `elements` do the same as the logged-in user.
///
/// These methods fail with an unauthorized error also if the user or the tenant does not exist, or
/// the user is not in the tenant.
///
/// Early access: it can change in any version.
class AccessRequestsService {
 private:
  friend class Client;
  explicit AccessRequestsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ACCESS_REQUESTS_H
