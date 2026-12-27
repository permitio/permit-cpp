#ifndef PERMIT_SERVICES_RESOURCES_H
#define PERMIT_SERVICES_RESOURCES_H

#include <memory>
#include <optional>
#include <string>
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

/// The page and the filters of ResourcesService::list and ResourcesService::all. A filter that is
/// not set, which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct ResourceListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of resources on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only resources whose name or key has this text.
  std::optional<std::string> search{};
  /// Lists only resources that have all of these values in their ResourceRead::type_attributes,
  /// such as `billing` for `owner`. A value is a text, a number, true or false. An empty map does
  /// not filter.
  ///
  /// The API compares the text of the values, with the same case. So `true` also finds the text
  /// `"true"`, and `10` does not find a value that was saved as `10.0`.
  ///
  /// The call throws std::invalid_argument for a blank name, and for a value that is a list, an
  /// object or null.
  JsonObject attributes{};
  /// Whether to list the resources that Permit defines itself too.
  bool include_built_in = false;
  /// Whether to ask for Page::total_count, which is not set without this. The API marks its
  /// parameter for this as deprecated.
  bool include_total_count = false;
};

/// The resources of an environment. A resource is a type of object to protect, such as `document`,
/// with its actions, attributes, roles and relations.
///
/// A method that acts on one resource takes the key or the ID of the resource. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class ResourcesService {
 public:
  /// Returns one page of the resources. `options` has the page and the filters, such as
  /// ResourceListOptions::search.
  [[nodiscard]] Page<ResourceRead> list(const ResourceListOptions& options = {}) const;
  /// Returns all resources that match, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<ResourceRead> all(const ResourceListOptions& options = {}) const;

  /// Returns a resource. Throws NotFoundError if there is no such resource.
  [[nodiscard]] ResourceRead get(std::string_view resource) const;

  /// Creates a resource, with the actions, attributes, roles and relations that it names, and
  /// returns the resource as the API stored it.
  ///
  /// Throws ConflictError if there is already a resource or a tenant role with this key. Throws
  /// NotFoundError if the resource names another resource, a role or a permission that does not
  /// exist.
  ResourceRead create(const ResourceCreate& resource) const;

  /// Changes a resource, and returns the resource after the change. Fields that are not set stay as
  /// they are, `nullptr` clears a field, and a field with a value replaces the whole old value.
  ///
  /// So new actions, attributes, roles or relations must name all that the resource is to keep. The
  /// API deletes the others, with all that ResourceActionsService::remove,
  /// ResourceAttributesService::remove, ResourceRolesService::remove and
  /// ResourceRelationsService::remove delete, and users can lose access. One that stays keeps the
  /// fields that its new definition does not set. For RoleBlockEditable::granted_to of a role, see
  /// DerivedRoleBlockEdit. A relation that stays gets a new description from the API, which
  /// replaces your own.
  ///
  /// Throws NotFoundError if there is no such resource, or if the changes name another resource, a
  /// role or a permission that does not exist.
  ResourceRead update(std::string_view resource, const ResourceUpdate& changes) const;

  /// Replaces the definition of a resource by `replacement`, or creates the resource if there is
  /// none. Returns the resource after the change.
  ///
  /// This removes the actions that the new definition does not have, and the permissions to perform
  /// them. It resets a URN that is not set. The description, type attributes, attributes, roles and
  /// relations stay as they are if they are not set. Attributes, roles or relations that are set
  /// replace all old ones, as in update().
  ///
  /// Throws NotFoundError if the definition names another resource, a role or a permission that
  /// does not exist.
  ResourceRead replace(std::string_view resource, const ResourceReplace& replacement) const;

  /// Deletes a resource with everything that belongs to it: its actions, action groups, attributes,
  /// relations, roles with their assignments, resource sets with their rules, and instances with
  /// their relationship tuples. The API also deletes the relations of other resources to it, and
  /// the role derivations that use them.
  ///
  /// Throws NotFoundError if there is no such resource, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view resource) const;

 private:
  friend class Client;
  explicit ResourcesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCES_H
