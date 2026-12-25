#ifndef PERMIT_SERVICES_RESOURCE_RELATIONS_H
#define PERMIT_SERVICES_RESOURCE_RELATIONS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The relations of a resource to other resources, such as a folder that is the parent of a
/// document. A relation is defined on its object, which is the document in this example, and names
/// its subject.
class ResourceRelationsService {
 private:
  friend class Client;
  explicit ResourceRelationsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_RELATIONS_H
