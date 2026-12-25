#ifndef PERMIT_SERVICES_RELATED_ROLES_H
#define PERMIT_SERVICES_RELATED_ROLES_H

#include <vector>

#include "client/caller.h"

namespace permit::detail {

/// Sends the call of a route that returns the ancestors or the descendants of a role. The API gives
/// them in the field `roles` of its reply, as a list or as a page of it.
template <class Role>
std::vector<Role> read_related_roles(const Caller& api, const Call& call) {
  const Reply reply = api.send(call, api.deadline(call));
  return api.decode_with(call, reply, [](const Json& json) {
    Json roles;
    ObjectReader(json, "RoleList").required("roles", roles);
    std::vector<Role> items;
    if (roles.type() == Json::Type::array) {
      items = Codec<std::vector<Role>>::read(roles, Where{"RoleList", "roles"});
    } else {
      ObjectReader(roles, "RoleList.roles").required("data", items);
    }
    return items;
  });
}

}  // namespace permit::detail

#endif  // PERMIT_SERVICES_RELATED_ROLES_H
