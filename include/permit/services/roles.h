#ifndef PERMIT_SERVICES_ROLES_H
#define PERMIT_SERVICES_ROLES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The tenant roles of an environment. A user has such a role in a tenant, and it can grant
/// permissions on every resource. For the roles of one resource, see ResourceRolesService::create.
class RolesService {
 private:
  friend class Client;
  explicit RolesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ROLES_H
