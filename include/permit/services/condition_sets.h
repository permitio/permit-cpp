#ifndef PERMIT_SERVICES_CONDITION_SETS_H
#define PERMIT_SERVICES_CONDITION_SETS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of ConditionSetsService::list and ConditionSetsService::all. A filter
/// that is not set, which is `std::nullopt`, does not filter. A blank one throws
/// std::invalid_argument.
struct ConditionSetListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of condition sets on a page, at most 100. If it is not set, `list` reads 30, and
  /// `all` reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only user sets, or only resource sets.
  std::optional<ConditionSetType> type{};
  /// Lists only condition sets whose name or key has this text.
  std::optional<std::string> search{};
  /// Whether to ask for Page::total_count, which is not set without this. The API marks its
  /// parameter for this as deprecated.
  bool include_total_count = false;
};

/// The condition sets of an environment. A user set holds the users, and a resource set the
/// resources, whose attributes match its conditions. A rule gives a user set a permission on a
/// resource set, see ConditionSetRulesService::create.
///
/// A set can have a parent of the same type, and for the same resource. It then holds only what
/// matches its own conditions and those of all sets above it.
///
/// A method that acts on one condition set takes its key or ID. It throws std::invalid_argument,
/// and sends nothing, for a text that cannot be one, such as a blank text or one with a slash.
class ConditionSetsService {
 public:
  /// Returns one page of the condition sets. The API leaves out the sets that it makes itself for
  /// roles and resources. get() can read them.
  ///
  /// `options` has the page and the filters, such as ConditionSetListOptions::type.
  [[nodiscard]] Page<ConditionSetRead> list(const ConditionSetListOptions& options = {}) const;
  /// Returns all condition sets that match, from the page of the options on, without those that
  /// list() leaves out. Only a loop over them sends requests.
  [[nodiscard]] Paged<ConditionSetRead> all(const ConditionSetListOptions& options = {}) const;

  /// Returns a condition set. Throws NotFoundError if there is no such condition set.
  [[nodiscard]] ConditionSetRead get(std::string_view condition_set) const;

  /// Creates a condition set, and returns it as the API stored it. To put it under a parent, give
  /// the ID of the parent and not its key, which the API answers with an error.
  ///
  /// The API refuses a condition set that has no conditions. It answers with status 400, so this
  /// throws a plain ApiError and not a ValidationError.
  ///
  /// The API also stores some conditions that it cannot apply, and this call does not report it. A
  /// later get() can name the problem, in ConditionSetRead::render_issue.
  ///
  /// Throws std::invalid_argument if a user set has a `resource_id`, which only a resource set
  /// has. A set without a `type` is a user set.
  ///
  /// Throws ConflictError if there is already a condition set or a role with this key. Throws
  /// NotFoundError if there is no such resource or parent. Throws ApiError with status 406 if the
  /// parent has another type or resource. Throws ValidationError if the API does not accept the
  /// conditions. ApiErrorDetails::additional_info can then hold a report for each problem.
  ConditionSetRead create(const ConditionSetCreate& condition_set) const;

  /// Changes a condition set, and returns it after the change. Fields that are not set stay as they
  /// are, `nullptr` clears a field, and each field that is set replaces the whole old value. A
  /// parent is given by its ID and not its key.
  ///
  /// The API also stores some conditions that it cannot apply, and this call does not report it.
  /// Checks then use the conditions from before this update until you correct them. A later get()
  /// can name the problem, in ConditionSetRead::render_issue.
  ///
  /// So do not empty the conditions to take access away. The API cannot apply an empty object, nor
  /// an empty group in a user set without a parent, and the users keep their access. A set with a
  /// parent and an empty group matches all that the parent matches. To take access away, delete the
  /// rules of the set with ConditionSetRulesService::remove, or delete the set.
  ///
  /// Throws NotFoundError if there is no such condition set or parent. Throws ApiError with status
  /// 406 if the parent has another type or resource, or is the condition set itself or a set below
  /// it. Throws ValidationError if the API does not accept the conditions.
  /// ApiErrorDetails::additional_info can then hold a report for each problem.
  ConditionSetRead update(std::string_view condition_set, const ConditionSetUpdate& changes) const;

  /// Deletes a condition set with its rules. The API also deletes all sets below it, which
  /// descendants() returns, with their rules, so users can lose access.
  ///
  /// Throws NotFoundError if there is no such condition set, unless an earlier attempt of this call
  /// may have deleted it.
  void remove(std::string_view condition_set) const;

  /// Returns the parent of a condition set, the parent of the parent, and so on. The API gives all
  /// of them in one reply. Throws NotFoundError if there is no such condition set.
  [[nodiscard]] std::vector<ConditionSetRead> ancestors(std::string_view condition_set) const;

  /// Returns the condition sets whose parent is a condition set, their own children, and so on, in
  /// the order of the API. The API gives all of them in one reply. Throws NotFoundError if there is
  /// no such condition set.
  [[nodiscard]] std::vector<ConditionSetRead> descendants(std::string_view condition_set) const;

 private:
  friend class Client;
  explicit ConditionSetsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_CONDITION_SETS_H
