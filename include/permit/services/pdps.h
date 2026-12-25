#ifndef PERMIT_SERVICES_PDPS_H
#define PERMIT_SERVICES_PDPS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The configurations of the PDPs of an environment. A refresh tells PDPs to read all their data
/// again now, for example after a change in an external data source. A refresh needs an API key
/// with write or admin access to the environment.
class PdpsService {
 private:
  friend class Client;
  explicit PdpsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PDPS_H
