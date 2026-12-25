#ifndef PERMIT_SERVICES_ELEMENTS_CONFIGS_H
#define PERMIT_SERVICES_ELEMENTS_CONFIGS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The configurations of Permit Elements.
///
/// Early access: it can change in any version.
class ElementsConfigsService {
 private:
  friend class Client;
  explicit ElementsConfigsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ELEMENTS_CONFIGS_H
