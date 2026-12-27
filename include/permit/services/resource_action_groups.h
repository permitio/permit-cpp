#ifndef PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H
#define PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H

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

/// The page and the filters of ResourceActionGroupsService::list and
/// ResourceActionGroupsService::all.
struct ResourceActionGroupListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of action groups on a page, at most 100. If it is not set, `list` reads 30, and
  /// `all` reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only action groups that have all of these values in their attributes, such as `high`
  /// for `risk`. A value is a text, a number, true or false. An empty map does not filter.
  ///
  /// The API compares the text of the values, with the same case. So `true` also finds the text
  /// `"true"`, and `10` does not find a value that was saved as `10.0`.
  ///
  /// The call throws std::invalid_argument for a blank name, and for a value that is a list, an
  /// object or null.
  JsonObject attributes{};
};

/// The action groups of a resource. A group names several actions of the resource, so that one
/// permission can stand for all of them.
///
/// A method takes the key or the ID of a resource or an action group. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class ResourceActionGroupsService {
 public:
  /// Returns one page of the action groups of a resource, without a total count. The page is empty
  /// if there is no such resource. `options` has the page and the filter,
  /// ResourceActionGroupListOptions::attributes.
  [[nodiscard]] Page<ResourceActionGroupRead> list(
      std::string_view resource, const ResourceActionGroupListOptions& options = {}) const;
  /// Returns all action groups of a resource that match, from the page of the options on, or none
  /// if there is no such resource. Only a loop over them sends requests, and it throws for a text
  /// that cannot be a resource.
  [[nodiscard]] Paged<ResourceActionGroupRead> all(
      std::string_view resource, const ResourceActionGroupListOptions& options = {}) const;

  /// Returns an action group. Throws NotFoundError if there is no such resource or action group.
  [[nodiscard]] ResourceActionGroupRead get(std::string_view resource,
                                            std::string_view action_group) const;

  /// Creates an action group, and returns the group as the API stored it.
  ///
  /// Throws ConflictError if the resource already has an action group or an action with this key.
  /// Throws NotFoundError if there is no such resource, or if it does not have an action that the
  /// group names.
  ResourceActionGroupRead create(std::string_view resource,
                                 const ResourceActionGroupCreate& action_group) const;

  /// Changes an action group, and returns the group after the change. Fields that are not set stay
  /// as they are, `nullptr` clears a field, and new actions or attributes replace all old ones.
  ///
  /// Throws NotFoundError if there is no such resource, action group or action.
  ResourceActionGroupRead update(std::string_view resource, std::string_view action_group,
                                 const ResourceActionGroupUpdate& changes) const;

  /// Deletes an action group, with the permissions that name it.
  ///
  /// Throws NotFoundError if there is no such resource or action group, unless an earlier attempt
  /// of this call may have deleted it.
  void remove(std::string_view resource, std::string_view action_group) const;

 private:
  friend class Client;
  explicit ResourceActionGroupsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ACTION_GROUPS_H
