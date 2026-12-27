#include <permit/client.h>

#include <chrono>
#include <memory>
#include <ostream>
#include <string>

#include <permit/permit.h>

#include "client/caller.h"
#include "client/client_state.h"
#include "json/print.h"

namespace permit {

Client::Client() : Client(ClientOptions()) {}

Client::Client(const ClientOptions& options) : state_(detail::open_client(options)) {}

Scope Client::get_scope() const { return state_->scope(); }

Client Client::with_scope(const Scope& scope) const { return Client(state_->with_scope(scope)); }

Client Client::with_timeout(std::chrono::milliseconds timeout) const {
  return Client(state_->with_timeout(timeout));
}

void Client::close() const noexcept { state_->close(); }

AccessRequestsService Client::access_requests() const {
  return AccessRequestsService(state_->caller());
}
ApiKeysService Client::api_keys() const { return ApiKeysService(state_->caller()); }
AuditLogsService Client::audit_logs() const { return AuditLogsService(state_->caller()); }
AuthZenService Client::auth_zen() const { return {state_->caller(), state_->settings().context}; }
ConditionSetRulesService Client::condition_set_rules() const {
  return ConditionSetRulesService(state_->caller());
}
ConditionSetsService Client::condition_sets() const {
  return ConditionSetsService(state_->caller());
}
ElementsService Client::elements() const { return ElementsService(state_->caller()); }
ElementsConfigsService Client::elements_configs() const {
  return ElementsConfigsService(state_->caller());
}
EnvironmentsService Client::environments() const { return EnvironmentsService(state_->caller()); }
GroupsService Client::groups() const { return GroupsService(state_->caller()); }
PdpsService Client::pdps() const { return PdpsService(state_->caller()); }
PolicyGuardsService Client::policy_guards() const { return PolicyGuardsService(state_->caller()); }
ProjectsService Client::projects() const { return ProjectsService(state_->caller()); }
ProxyConfigsService Client::proxy_configs() const { return ProxyConfigsService(state_->caller()); }
RelationshipTuplesService Client::relationship_tuples() const {
  return RelationshipTuplesService(state_->caller());
}
ResourceActionGroupsService Client::resource_action_groups() const {
  return ResourceActionGroupsService(state_->caller());
}
ResourceActionsService Client::resource_actions() const {
  return ResourceActionsService(state_->caller());
}
ResourceAttributesService Client::resource_attributes() const {
  return ResourceAttributesService(state_->caller());
}
ResourceInstancesService Client::resource_instances() const {
  return ResourceInstancesService(state_->caller());
}
ResourceRelationsService Client::resource_relations() const {
  return ResourceRelationsService(state_->caller());
}
ResourceRolesService Client::resource_roles() const {
  return ResourceRolesService(state_->caller());
}
ResourcesService Client::resources() const { return ResourcesService(state_->caller()); }
RoleAssignmentsService Client::role_assignments() const {
  return RoleAssignmentsService(state_->caller());
}
RolesService Client::roles() const { return RolesService(state_->caller()); }
TenantsService Client::tenants() const { return TenantsService(state_->caller()); }
UserAttributesService Client::user_attributes() const {
  return UserAttributesService(state_->caller());
}
UserInvitesService Client::user_invites() const { return UserInvitesService(state_->caller()); }
UsersService Client::users() const { return UsersService(state_->caller()); }

std::ostream& operator<<(std::ostream& out, const Client& client) {
  const detail::Settings& settings = client.state_->settings();
  return out << detail::ModelText("Client")
                    .add("api", settings.api.address())
                    .add("pdp", settings.pdp.address())
                    .finish();
}

}  // namespace permit
