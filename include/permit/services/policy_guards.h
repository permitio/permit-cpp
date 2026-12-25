#ifndef PERMIT_SERVICES_POLICY_GUARDS_H
#define PERMIT_SERVICES_POLICY_GUARDS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// Policy guards, which set permissions for several projects at once and lock them there. A guard
/// scope names the projects, and its rules are the permissions.
///
/// Guards belong to the organization of the API key. The project and the environment of the client
/// do not apply. The calls need an API key of the organization with admin access. With the key of a
/// project or an environment, PolicyGuardsService::list_scopes gives no scopes and no error, also
/// when there is one. The other calls then fail with a forbidden or a not-found error.
///
/// Early access: it can change in any version.
class PolicyGuardsService {
 private:
  friend class Client;
  explicit PolicyGuardsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_POLICY_GUARDS_H
