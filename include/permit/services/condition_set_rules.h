#ifndef PERMIT_SERVICES_CONDITION_SET_RULES_H
#define PERMIT_SERVICES_CONDITION_SET_RULES_H

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of ConditionSetRulesService::list and ConditionSetRulesService::all. A
/// filter that is not set, which is `std::nullopt`, does not filter. A blank one throws
/// std::invalid_argument.
struct ConditionSetRuleListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of rules on a page, at most 100. If it is not set, `list` reads 30, and `all` reads
  /// pages of 100.
  std::optional<int> per_page{};
  /// Lists only the rules of a user set, by the key of the set.
  std::optional<std::string> user_set{};
  /// Lists only the rules that give the permission to perform an action. It takes only the key of
  /// the action, such as `read`. The API finds no rule for an action that is given with its
  /// resource, such as `document:read`.
  std::optional<std::string> permission{};
  /// Lists only the rules for a resource set, by the key of the set.
  std::optional<std::string> resource_set{};
};

/// The condition set rules of an environment. A rule gives the users of a user set a permission on
/// the resources of a resource set, see ConditionSetsService::create.
class ConditionSetRulesService {
 public:
  /// Returns one page of the rules. `options` has the page and the filters, such as
  /// ConditionSetRuleListOptions::user_set.
  [[nodiscard]] Page<ConditionSetRuleRead> list(
      const ConditionSetRuleListOptions& options = {}) const;
  /// Returns all rules that match, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<ConditionSetRuleRead> all(
      const ConditionSetRuleListOptions& options = {}) const;

  /// Creates a rule, and returns the rules that the API created. After a ServerError or a
  /// ConnectionError, the rule may exist, and list() tells.
  ///
  /// Throws ConflictError if there is already such a rule. Throws NotFoundError if there is no such
  /// user set, resource set or action.
  std::vector<ConditionSetRuleRead> create(const ConditionSetRuleCreate& rule) const;

  /// Deletes a rule.
  ///
  /// Throws NotFoundError if there is no such rule, also if an earlier attempt of this call may
  /// have deleted it.
  void remove(const ConditionSetRuleRemove& rule) const;

 private:
  friend class Client;
  explicit ConditionSetRulesService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_CONDITION_SET_RULES_H
