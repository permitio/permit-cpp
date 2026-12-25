#ifndef PERMIT_SERVICES_RESOURCE_INSTANCES_H
#define PERMIT_SERVICES_RESOURCE_INSTANCES_H

#include <memory>
#include <utility>

#include <permit/client_options.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The resource instances of an environment, which are the objects to protect, such as one document
/// in a tenant. A method that acts on one instance takes it with its resource, such as
/// `document:doc-1`, or takes its ID.
///
/// Attributes take numbers from -2^63 to 2^64-1. Send a larger number as text. An integer keeps
/// every digit, and a decimal is rounded to 64-bit floating point.
class ResourceInstancesService {
 public:
  /// Returns a copy of the service whose calls wait until the PDP container has the change. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after
  /// it comes from ClientOptions::wait_for_sync.
  ///
  /// A call of the copy that cannot wait throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] ResourceInstancesService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit ResourceInstancesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_INSTANCES_H
