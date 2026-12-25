#ifndef PERMIT_SERVICES_API_KEYS_H
#define PERMIT_SERVICES_API_KEYS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The API keys of the organization. The scope of the client does not apply here.
///
/// To read, create, delete or rotate a key, the client needs an API key with admin access to the
/// organization, project or environment that the key is for. ApiKeysService::list and
/// ApiKeysService::get_environment_key say what they need.
///
/// The secret of a key is a value that does not print.
class ApiKeysService {
 private:
  friend class Client;
  explicit ApiKeysService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_API_KEYS_H
