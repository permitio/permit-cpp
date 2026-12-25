#ifndef PERMIT_SERVICES_RESOURCES_H
#define PERMIT_SERVICES_RESOURCES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The resources of an environment. A resource is a type of object to protect, such as `document`,
/// with its actions, attributes, roles and relations.
class ResourcesService {
 private:
  friend class Client;
  explicit ResourcesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCES_H
