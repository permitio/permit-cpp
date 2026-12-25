#ifndef PERMIT_SERVICES_TENANTS_H
#define PERMIT_SERVICES_TENANTS_H

#include <memory>
#include <utility>

#include <permit/client_options.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The tenants of an environment, and the users that belong to them. A method takes a tenant or a
/// user by key or ID.
class TenantsService {
 public:
  /// Returns a copy of the service whose calls wait until the PDP container has the change. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after
  /// it comes from ClientOptions::wait_for_sync.
  ///
  /// A call of the copy that cannot wait throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] TenantsService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit TenantsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_TENANTS_H
