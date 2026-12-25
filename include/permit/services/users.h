#ifndef PERMIT_SERVICES_USERS_H
#define PERMIT_SERVICES_USERS_H

#include <memory>
#include <string_view>
#include <utility>

#include <permit/client_options.h>
#include <permit/models.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The users of an environment, and their roles. A method that acts on one user takes the key or
/// the ID of the user. To list or change the roles of several users, see
/// RoleAssignmentsService::bulk_assign.
class UsersService {
 public:
  /// Returns a user. Throws NotFoundError if there is no such user.
  [[nodiscard]] UserRead get(std::string_view user) const;
  /// Creates a user, with the role assignments that it has, and returns the user as the API stored
  /// it. A wait is for the user: a role can reach the PDP later, such as one on a resource
  /// instance.
  ///
  /// Throws ConflictError if there is already a user with this key, or if a role assignment names a
  /// resource instance of another tenant. Throws NotFoundError if a role assignment names a role, a
  /// tenant or a resource that does not exist.
  UserRead create(const UserCreate& user) const;

  /// Returns a copy of the service whose calls wait until the PDP container has the change. The
  /// time limit of a call is longer by this wait. What `wait` does not say about the time after
  /// it comes from ClientOptions::wait_for_sync.
  ///
  /// A call of the copy that cannot wait throws std::logic_error. So does this call, if
  /// ClientOptions::facts_via_pdp is not set.
  [[nodiscard]] UsersService wait_for_sync(const SyncWait& wait) const;

 private:
  friend class Client;
  explicit UsersService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USERS_H
