#ifndef PERMIT_SERVICES_RESOURCE_ACTIONS_H
#define PERMIT_SERVICES_RESOURCE_ACTIONS_H

#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include <permit/json.h>
#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of ResourceActionsService::list and ResourceActionsService::all.
struct ResourceActionListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of actions on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only actions that have all of these values in their attributes, such as `high` for
  /// `risk`. A value is a text, a number, true or false. An empty map does not filter.
  ///
  /// The API compares the text of the values, with the same case. So `true` also finds the text
  /// `"true"`, and `10` does not find a value that was saved as `10.0`.
  ///
  /// The call throws std::invalid_argument for a blank name, and for a value that is a list, an
  /// object or null.
  JsonObject attributes{};
};

/// The actions of a resource, such as `read`. A role or a condition set permits a user to perform
/// an action on a resource.
///
/// A method takes the key or the ID of a resource or an action. It throws std::invalid_argument,
/// and sends nothing, for a text that cannot be one, such as a blank text or one with a slash.
class ResourceActionsService {
 public:
  /// Returns one page of the actions of a resource, without a total count. The page is empty if
  /// there is no such resource. `options` has the page and the filter,
  /// ResourceActionListOptions::attributes.
  [[nodiscard]] Page<ResourceActionRead> list(std::string_view resource,
                                              const ResourceActionListOptions& options = {}) const;
  /// Returns all actions of a resource that match, from the page of the options on, or none if
  /// there is no such resource. Only a loop over them sends requests, and it throws for a text that
  /// cannot be a resource.
  [[nodiscard]] Paged<ResourceActionRead> all(std::string_view resource,
                                              const ResourceActionListOptions& options = {}) const;

  /// Returns an action. Throws NotFoundError if there is no such resource or action.
  [[nodiscard]] ResourceActionRead get(std::string_view resource, std::string_view action) const;

  /// Creates an action, and returns the action as the API stored it.
  ///
  /// Throws ConflictError if the resource already has an action or an action group with this key.
  /// Throws NotFoundError if there is no such resource.
  ResourceActionRead create(std::string_view resource, const ResourceActionCreate& action) const;

  /// Changes an action, and returns the action after the change. Fields that are not set stay as
  /// they are, `nullptr` clears a field, and new attributes replace all old ones.
  ///
  /// Throws NotFoundError if there is no such resource or action.
  ResourceActionRead update(std::string_view resource, std::string_view action,
                            const ResourceActionUpdate& changes) const;

  /// Deletes an action, with the permissions and the condition set rules that allow it. Action
  /// groups lose it too.
  ///
  /// Throws NotFoundError if there is no such resource or action, unless an earlier attempt of this
  /// call may have deleted it.
  void remove(std::string_view resource, std::string_view action) const;

 private:
  friend class Client;
  explicit ResourceActionsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ACTIONS_H
