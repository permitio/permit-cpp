#include <permit/client.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "client/caller.h"
#include "client/client_state.h"

namespace permit {
namespace {

/// The checks are not written yet.
[[noreturn]] void throw_unfinished(const std::shared_ptr<detail::ClientState>& state,
                                   const char* method) {
  state->caller()->require_open();
  throw std::logic_error(std::string(method) + " is not implemented");
}

}  // namespace

Resource::Resource(std::string_view type_or_object)
    : type(type_or_object.substr(0, type_or_object.find(':'))) {
  if (type.size() < type_or_object.size()) key = type_or_object.substr(type.size() + 1);
}

bool Client::check(const User&, std::string_view, const Resource&, const JsonObject&) const {
  throw_unfinished(state_, "check");
}

std::vector<Decision> Client::bulk_check(const std::vector<CheckRequest>&) const {
  throw_unfinished(state_, "bulk_check");
}

std::vector<TenantDetails> Client::check_in_all_tenants(const User&, std::string_view,
                                                        const Resource&, const JsonObject&) const {
  throw_unfinished(state_, "check_in_all_tenants");
}

bool Client::check_url(const User&, std::string_view, std::string_view, std::string_view,
                       const JsonObject&) const {
  throw_unfinished(state_, "check_url");
}

std::vector<TenantDetails> Client::get_user_tenants(const User&, const JsonObject&) const {
  throw_unfinished(state_, "get_user_tenants");
}

std::map<std::string, ObjectPermissions> Client::get_user_permissions(
    const UserPermissionsQuery&) const {
  throw_unfinished(state_, "get_user_permissions");
}

AuthorizedUsers Client::get_authorized_users(std::string_view, const Resource&,
                                             const JsonObject&) const {
  throw_unfinished(state_, "get_authorized_users");
}

Page<LocalRoleAssignment> Client::get_local_role_assignments(
    const LocalRoleAssignmentListOptions&) const {
  throw_unfinished(state_, "get_local_role_assignments");
}

Paged<LocalRoleAssignment> Client::get_all_local_role_assignments(
    const LocalRoleAssignmentListOptions&) const {
  throw_unfinished(state_, "get_all_local_role_assignments");
}

}  // namespace permit
