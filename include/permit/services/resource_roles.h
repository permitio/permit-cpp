#ifndef PERMIT_SERVICES_RESOURCE_ROLES_H
#define PERMIT_SERVICES_RESOURCE_ROLES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The roles of a resource, and their derivations. A user has such a role on one instance of the
/// resource, such as `editor` on one document.
///
/// A role derivation gives the role to users who have another role on a related resource. For
/// example, the owner of a folder is an editor of each document in it.
class ResourceRolesService {
 private:
  friend class Client;
  explicit ResourceRolesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ROLES_H
