#ifndef PERMIT_SERVICES_GROUPS_H
#define PERMIT_SERVICES_GROUPS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of GroupsService::list and GroupsService::all. A filter that is not
/// set, which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct GroupListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of groups on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only the groups of one tenant, by its key or ID.
  std::optional<std::string> tenant{};
  /// Lists only the groups of one resource type, by its key or ID, such as `group`.
  ///
  /// The API answers with status 400 if the type has no role `member`, for example after its last
  /// group was deleted.
  std::optional<std::string> resource{};
  /// Lists only the groups whose key has this text.
  std::optional<std::string> search{};
};

/// The groups of an environment. The members of a group are users, and they get the roles that the
/// group has on objects. A group can join another group, and its members then get the roles of that
/// group too, see GroupsService::join_group.
///
/// A group is an object of a resource type, which is `group` unless GroupsService::create names
/// another. The methods take a group as `support` for the type `group`, as `team:support` for
/// another type, or by its ID. The `group_instance_key` of a returned group is the key without the
/// type. The lists of the users, roles, children and parents of a group take the key and not the
/// ID.
///
/// A group belongs to one tenant, and its users and roles are always assigned in that tenant.
///
/// In those four lists, name a group with the key `direct` as `group:direct`. The API reads
/// `direct` alone as another operation.
///
/// The API reads a key in the form of a UUID as an ID. If the key of a group has that form, put
/// `group:` in front of it too. Otherwise the API does not find the group, and the list of its
/// users is empty. Only a GroupAssignment always takes the key alone.
///
/// A method throws std::invalid_argument, and sends nothing, for a group or a user that cannot be
/// one, such as a blank text or one with a slash.
class GroupsService {
 public:
  /// Returns one page of the groups. `options` has the page and the filters, such as
  /// GroupListOptions::tenant.
  [[nodiscard]] Page<GroupRead> list(const GroupListOptions& options = {}) const;
  /// Returns all groups that match, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<GroupRead> all(const GroupListOptions& options = {}) const;

  /// Returns a group. Throws NotFoundError if there is no such group.
  [[nodiscard]] GroupRead get(std::string_view group) const;

  /// Creates a group, and returns it. If the environment does not have its resource type yet, the
  /// API creates it. If the type has no role `member`, the API also creates that role, without
  /// permissions.
  ///
  /// Throws ConflictError if the group exists. Throws NotFoundError if the tenant does not exist.
  GroupWithMembers create(const GroupCreate& group) const;

  /// Deletes a group. Its members lose the roles that they had through it.
  ///
  /// If this was the last object of its resource type, the API also deletes the role `member` of
  /// the type with the permissions that you gave it. create() makes the role again, but without
  /// permissions.
  ///
  /// Throws NotFoundError if there is no such group, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view group) const;

  /// Makes a user a member of a group, and returns the group. It takes the user first, by key or
  /// ID.
  ///
  /// `assignment` has only a tenant, which is that of the group and not one of the user. The API
  /// requires it but does not use it: the user is always assigned in the tenant of the group.
  ///
  /// Throws NotFoundError if there is no such group or user.
  GroupWithMembers assign_user_to_group(std::string_view user, std::string_view group,
                                        const GroupAssignUser& assignment) const;

  /// Removes a user from a group. It takes the user first, by key or ID. Removing one who is not a
  /// member also succeeds. `assignment` has the tenant of the group, as in assign_user_to_group().
  ///
  /// Throws NotFoundError if there is no such group or user.
  void remove_user_from_group(std::string_view user, std::string_view group,
                              const GroupAssignUser& assignment) const;

  /// Returns one page of the users who are members of a group. It takes the key of the group and
  /// not its ID. The page is empty if there is no such group. `options` says which page to read,
  /// and how many items it has.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<GroupUserRead> list_users(std::string_view group,
                                               const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `group` is the key of the group, as in list_users().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<GroupUserRead> all_users(std::string_view group,
                                               const ListOptions& options = {}) const;

  /// Gives a group a role on an object, and returns the group. The members of the group get the
  /// role. If the object does not exist, the API creates it in the tenant of the group. Name the
  /// object by its key: the API reads an ID here as the key of a new object.
  ///
  /// GroupAddRole::tenant is the tenant of the group. The API requires it but does not use it: the
  /// role is always assigned in the tenant of the group.
  ///
  /// Throws ConflictError if the object is in another tenant than the group. Throws NotFoundError
  /// if there is no such group, role or resource type.
  GroupWithMembers assign_role_to_group(std::string_view group, const GroupAddRole& role) const;

  /// Takes a role on an object from a group. GroupAddRole::tenant is the tenant of the group, as in
  /// assign_role_to_group().
  ///
  /// If the group does not have the role, the call either succeeds or throws NotFoundError,
  /// depending on the roles of the other groups. So it can throw also after an earlier attempt of
  /// this call that removed the role.
  ///
  /// Throws NotFoundError if there is no such group, role or object.
  void remove_role_from_group(std::string_view group, const GroupAddRole& role) const;

  /// Returns one page of the roles that a group has on objects. It takes the key of the group and
  /// not its ID. `options` says which page to read, and how many items it has.
  ///
  /// The groups that this group joined are not in this list, and their roles also count for its
  /// members. To review or remove the access of a group, read RelationshipTuplesService::all with
  /// the group as the subject, such as `group:support`. Each tuple names an object, or a group that
  /// this group joined.
  ///
  /// Throws NotFoundError if there is no such group.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<GroupRoleRead> list_roles(std::string_view group,
                                               const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `group` is the key of the group, as in list_roles().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<GroupRoleRead> all_roles(std::string_view group,
                                               const ListOptions& options = {}) const;

  /// Lets a group join another group of the same resource type, and returns the group that joins.
  /// Its members then get the roles of the group that it joins, and not the reverse.
  ///
  /// For example, if `backend` joins `engineering`, the members of `backend` get the roles of
  /// `engineering`. The members of `engineering` get nothing from `backend`. The API calls
  /// `engineering` a child of `backend`, see list_children().
  ///
  /// `member` is the group that joins, and `group` names the one that it joins, by its ID or by its
  /// key without the resource type.
  ///
  /// If the reply is lost, the client does not send the request again, because the API refuses a
  /// group that has joined already.
  ///
  /// Throws ConflictError if the group has joined the other one already. Throws NotFoundError if
  /// one of the groups does not exist.
  GroupWithMembers join_group(std::string_view member, const GroupAssignment& group) const;

  /// Lets a group leave a group that it joined with join_group(). Its members lose the roles that
  /// they had through that group. Leaving a group that it has not joined also succeeds.
  ///
  /// `member` is the group that leaves, and `group` names the one that it leaves, by its ID or by
  /// its key without the resource type.
  ///
  /// Throws NotFoundError if one of the groups does not exist, or if no group of this resource type
  /// has ever joined another.
  void leave_group(std::string_view member, const GroupAssignment& group) const;

  /// Returns one page of the children of a group: the groups that it has joined. The members of the
  /// group get the roles of its children. It takes the key of the group and not its ID. `options`
  /// says which page to read, and how many items it has.
  ///
  /// Name a group from this list by its type and its key, such as `team:support`. GroupRead::id is
  /// here the ID of the relationship between the two groups, not of the group.
  ///
  /// Throws NotFoundError if there is no such group.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<GroupRead> list_children(std::string_view group,
                                              const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `group` is the key of the group, as in list_children().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<GroupRead> all_children(std::string_view group,
                                              const ListOptions& options = {}) const;

  /// Returns one page of the parents of a group: the groups that have joined it. The members of the
  /// parents get the roles of the group. It takes the key of the group and not its ID. `options`
  /// says which page to read, and how many items it has.
  ///
  /// Name a group from this list by its type and its key, such as `team:support`. GroupRead::id is
  /// here the ID of the relationship between the two groups, not of the group.
  ///
  /// Throws NotFoundError if there is no such group.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<GroupRead> list_parents(std::string_view group,
                                             const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `group` is the key of the group, as in list_parents().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<GroupRead> all_parents(std::string_view group,
                                             const ListOptions& options = {}) const;

 private:
  friend class Client;
  explicit GroupsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_GROUPS_H
