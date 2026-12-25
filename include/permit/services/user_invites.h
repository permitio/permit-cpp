#ifndef PERMIT_SERVICES_USER_INVITES_H
#define PERMIT_SERVICES_USER_INVITES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The invites for people to become users with a role in a tenant.
class UserInvitesService {
 private:
  friend class Client;
  explicit UserInvitesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USER_INVITES_H
