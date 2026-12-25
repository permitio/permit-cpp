#ifndef PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H
#define PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The attributes that instances of a resource can have, with the type of each one. Conditions of a
/// resource set can use them.
class ResourceAttributesService {
 private:
  friend class Client;
  explicit ResourceAttributesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ATTRIBUTES_H
