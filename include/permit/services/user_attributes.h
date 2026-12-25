#ifndef PERMIT_SERVICES_USER_ATTRIBUTES_H
#define PERMIT_SERVICES_USER_ATTRIBUTES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The attributes that users can have, with the type of each one. Conditions of a user set can use
/// them.
class UserAttributesService {
 private:
  friend class Client;
  explicit UserAttributesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USER_ATTRIBUTES_H
