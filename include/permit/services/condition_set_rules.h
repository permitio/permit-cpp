#ifndef PERMIT_SERVICES_CONDITION_SET_RULES_H
#define PERMIT_SERVICES_CONDITION_SET_RULES_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The condition set rules of an environment. A rule gives the users of a user set a permission on
/// the resources of a resource set, see ConditionSetsService::create.
class ConditionSetRulesService {
 private:
  friend class Client;
  explicit ConditionSetRulesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_CONDITION_SET_RULES_H
