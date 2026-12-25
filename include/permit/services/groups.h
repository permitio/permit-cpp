#ifndef PERMIT_SERVICES_GROUPS_H
#define PERMIT_SERVICES_GROUPS_H

#include <memory>
#include <utility>

namespace permit {

class Client;
namespace detail {
class Caller;
}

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
class GroupsService {
 private:
  friend class Client;
  explicit GroupsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_GROUPS_H
