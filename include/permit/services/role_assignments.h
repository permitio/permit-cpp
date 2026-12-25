#ifndef PERMIT_SERVICES_ROLE_ASSIGNMENTS_H
#define PERMIT_SERVICES_ROLE_ASSIGNMENTS_H

#include <memory>
#include <utility>

#include <permit/client_options.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The role assignments of an environment. An assignment gives a user a role in a tenant, or on one
/// resource instance.
///
/// The first role in a tenant also makes the user a member of the tenant, and removing the last one
/// ends the membership.
class RoleAssignmentsService {
 public:
  /// Returns a copy of the service whose calls wait until the PDP container has the change. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after
  /// it comes from ClientOptions::wait_for_sync.
  ///
  /// A call of the copy that cannot wait throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] RoleAssignmentsService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit RoleAssignmentsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ROLE_ASSIGNMENTS_H
