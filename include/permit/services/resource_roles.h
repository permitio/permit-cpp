#ifndef PERMIT_SERVICES_RESOURCE_ROLES_H
#define PERMIT_SERVICES_RESOURCE_ROLES_H

#include <memory>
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

/// The roles of a resource, and their derivations. A user has such a role on one instance of the
/// resource, such as `editor` on one document.
///
/// A role derivation gives the role to users who have another role on a related resource. For
/// example, the owner of a folder is an editor of each document in it.
///
/// Each method takes the key or the ID of the resource first, and then the key or the ID of the
/// role. It throws std::invalid_argument, and sends nothing, for a text that cannot be one, such as
/// a blank text or one with a slash.
class ResourceRolesService {
 public:
  /// Returns one page of the roles of a resource. The page is empty if there is no such resource.
  /// `options` says which page to read, and how many items it has.
  [[nodiscard]] Page<ResourceRoleRead> list(std::string_view resource,
                                            const ListOptions& options = {}) const;
  /// Returns all roles of a resource, from the page of the options on, or none if there is no such
  /// resource. Only a loop over them sends requests.
  [[nodiscard]] Paged<ResourceRoleRead> all(std::string_view resource,
                                            const ListOptions& options = {}) const;

  /// Returns a role of a resource. Throws NotFoundError if there is no such resource or role.
  [[nodiscard]] ResourceRoleRead get(std::string_view resource, std::string_view role) const;

  /// Creates a role of a resource, and returns the role as the API stored it.
  ///
  /// Throws ConflictError if the resource already has a role with this key. Throws NotFoundError if
  /// there is no such resource, or if the role names a permission or a role that the resource does
  /// not have.
  ResourceRoleRead create(std::string_view resource, const ResourceRoleCreate& role) const;

  /// Changes a role of a resource, and returns the role after the change. Fields that are not set
  /// stay as they are, `nullptr` clears a field, and each field that is set replaces the whole old
  /// value, except for ResourceRoleUpdate::granted_to, see DerivedRoleBlockEdit. To add or remove
  /// single permissions, use assign_permissions() and remove_permissions().
  ///
  /// Throws NotFoundError if there is no such resource or role, or if the update names a permission
  /// or a role that the resource does not have.
  ResourceRoleRead update(std::string_view resource, std::string_view role,
                          const ResourceRoleUpdate& changes) const;

  /// Deletes a role of a resource with everything that belongs to it: its permissions, its
  /// assignments to users and its derivations. The API also deletes the derivations that give other
  /// roles to users who have this one. The roles that extend it stay, without the permissions that
  /// they had from it.
  ///
  /// Throws NotFoundError if there is no such resource or role, unless an earlier attempt of this
  /// call may have deleted it.
  void remove(std::string_view resource, std::string_view role) const;

  /// Returns the roles that a role extends, those that they extend, and so on. Throws NotFoundError
  /// if there is no such resource or role.
  [[nodiscard]] std::vector<ResourceRoleRead> ancestors(std::string_view resource,
                                                        std::string_view role) const;

  /// Returns the roles that extend a role, those that extend them, and so on. Throws NotFoundError
  /// if there is no such resource or role.
  [[nodiscard]] std::vector<ResourceRoleRead> descendants(std::string_view resource,
                                                          std::string_view role) const;

  /// Adds permissions to a role of a resource, which keeps those that it has, and returns the role
  /// after the change. Each permission is only the key of an action or an action group of the
  /// resource, such as `read` and not `document:read`.
  ///
  /// Throws NotFoundError if there is no such resource, role, action or action group.
  ResourceRoleRead assign_permissions(std::string_view resource, std::string_view role,
                                      const std::vector<std::string>& permissions) const;

  /// Removes permissions from a role of a resource, and returns the role after the change. Each
  /// permission is only the key of an action or an action group of the resource, such as `read`.
  /// Permissions that the role does not have are skipped without an error, and so is a permission
  /// that is given with its resource, such as `document:read`.
  ///
  /// Throws NotFoundError if there is no such resource or role.
  ResourceRoleRead remove_permissions(std::string_view resource, std::string_view role,
                                      const std::vector<std::string>& permissions) const;

  /// Creates a role derivation, and returns it. It gives the role to users who have the role of
  /// `rule` on a related resource. The rule has that role, its resource, and the relation between
  /// the two resources.
  ///
  /// The API does not keep the settings of the rule, so users have the role without them from this
  /// call on. For a rule with settings, use update() instead: give it all rules that the role is to
  /// have in ResourceRoleUpdate::granted_to, with the settings of the new one.
  ///
  /// Throws ConflictError if the role already has this derivation. Throws NotFoundError if there is
  /// no such resource, role or relation.
  DerivedRoleRuleRead create_role_derivation(std::string_view resource, std::string_view role,
                                             const DerivedRoleRuleCreate& rule) const;

  /// Deletes a role derivation. `resource` and `role` are those that users get from it, as in
  /// create_role_derivation(). `rule` has the role that gives them, its resource, and the relation
  /// between the two resources.
  ///
  /// Throws NotFoundError if there is no such resource, role or derivation, also if an earlier
  /// attempt of this call may have deleted the derivation.
  void delete_role_derivation(std::string_view resource, std::string_view role,
                              const DerivedRoleRuleDelete& rule) const;

  /// Replaces the conditions for all derivations of a role, including those that it gets later, and
  /// returns the conditions after the change.
  ///
  /// Throws NotFoundError if there is no such resource or role.
  RoleDerivationSettings update_role_derivation_conditions(
      std::string_view resource, std::string_view role,
      const RoleDerivationSettings& conditions) const;

 private:
  friend class Client;
  explicit ResourceRolesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_RESOURCE_ROLES_H
