#ifndef PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H
#define PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The action groups of a resource. A group names several actions of the resource, so that one
/// permission can stand for all of them.
class ResourceActionGroupsService {
 private:
  friend class Client;
  explicit ResourceActionGroupsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H
