#ifndef PERMIT_SERVICES_CONDITION_SETS_H
#define PERMIT_SERVICES_CONDITION_SETS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The condition sets of an environment. A user set holds the users, and a resource set the
/// resources, whose attributes match its conditions. A rule gives a user set a permission on a
/// resource set, see ConditionSetRulesService::create.
///
/// A set can have a parent of the same type, and for the same resource. It then holds only what
/// matches its own conditions and those of all sets above it.
class ConditionSetsService {
 private:
  friend class Client;
  explicit ConditionSetsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_CONDITION_SETS_H
