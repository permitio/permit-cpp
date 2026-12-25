#ifndef PERMIT_SERVICES_AUDIT_LOGS_H
#define PERMIT_SERVICES_AUDIT_LOGS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The audit logs of an environment, which record the decisions of its PDPs. A decision appears
/// here some time after the PDP made it.
///
/// An audit log holds what the application sent to the PDP, such as the attributes of a user. Its
/// text form leaves these values out, and still shows keys.
class AuditLogsService {
 private:
  friend class Client;
  explicit AuditLogsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_AUDIT_LOGS_H
