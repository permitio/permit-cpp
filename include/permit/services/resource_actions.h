#ifndef PERMIT_SERVICES_RESOURCE_ACTIONS_H
#define PERMIT_SERVICES_RESOURCE_ACTIONS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The actions of a resource, such as `read`. A role or a condition set permits a user to perform
/// an action on a resource.
class ResourceActionsService {
 private:
  friend class Client;
  explicit ResourceActionsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ACTIONS_H
