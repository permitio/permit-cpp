#ifndef PERMIT_CLIENT_H
#define PERMIT_CLIENT_H

#include <chrono>
#include <cstddef>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/checks.h>
#include <permit/client_options.h>
#include <permit/page.h>

namespace permit {

class AccessRequestsService;
class ApiKeysService;
class AuditLogsService;
class AuthZenService;
class ConditionSetRulesService;
class ConditionSetsService;
class ElementsService;
class ElementsConfigsService;
class EnvironmentsService;
class GroupsService;
class PdpsService;
class PolicyGuardsService;
class ProjectsService;
class ProxyConfigsService;
class RelationshipTuplesService;
class ResourceActionGroupsService;
class ResourceActionsService;
class ResourceAttributesService;
class ResourceInstancesService;
class ResourceRelationsService;
class ResourceRolesService;
class ResourcesService;
class RoleAssignmentsService;
class RolesService;
class TenantsService;
class UserAttributesService;
class UserInvitesService;
class UsersService;

namespace detail {
class ClientState;
}

/// The entry point of the SDK. Create one client and share it between threads.
///
///     permit::ClientOptions options;
///     options.pdp_url = "http://localhost:7766";
///     options.timeout = std::chrono::seconds(10);
///     const permit::Client client(options);
///
/// A setting that you leave out comes from the environment, such as the API key from
/// PERMIT_API_KEY, or has a default. See ClientOptions.
///
/// A copy is another name for the same client: it shares the connections, and close() on one closes
/// all. The connections also close with the last copy, and with the last service that a client
/// returned.
///
/// Every method that sends a request throws permit::Error if it fails, std::invalid_argument for a
/// value that cannot be sent, and std::logic_error after close(). A null pointer is no value for a
/// std::string_view or a std::string: test a `const char*` before you pass it.
class Client {
 public:
  /// Takes every setting from the environment, as ClientOptions says. Throws as the other
  /// constructor.
  Client();
  /// Throws std::invalid_argument for a setting that is missing or not valid, and std::logic_error
  /// if the SDK cannot use the libcurl of this process. It sends nothing: get_scope() is the call
  /// that checks the API key.
  explicit Client(const ClientOptions& options);
  // No move: a client that was moved from would be a client that crashes.
  /// Creates another name for the same client.
  Client(const Client&) = default;
  /// Makes this another name for the same client.
  Client& operator=(const Client&) = default;
  /// Closes the connections if this is the last copy.
  ~Client() = default;

  /// Returns whether the user may do the action on the resource.
  ///
  ///     permit::Resource report("document", "report-7");
  ///     report.tenant = "acme";
  ///     try {
  ///       const bool allowed = client.check("alice", "read", report);
  ///       std::cout << (allowed ? "Here is the report\n" : "No access\n");
  ///     } catch (const permit::Error& error) {
  ///       std::cout << "No access, because the check failed: " << error.what();
  ///     }
  ///
  /// False always means that the PDP denied it. Every failure throws, and is never false. The cloud
  /// PDP does not evaluate attribute-based rules, and does not say so.
  ///
  /// `context` is what your own policy code can read about the request, such as an IP address. The
  /// conditions of user sets and resource sets do not read it. It is merged with
  /// ClientOptions::context, and wins for the same name.
  ///
  /// Throws std::invalid_argument for a blank action, for a resource without a tenant if the client
  /// has no default tenant, and for a value that JSON cannot hold.
  [[nodiscard]] bool check(const User& user, std::string_view action, const Resource& resource,
                           const JsonObject& context = {}) const;

  /// Makes several checks with one request, and returns one decision for each check, in the same
  /// order. An empty list sends nothing.
  ///
  ///     const std::vector<permit::Decision> decisions = client.bulk_check({
  ///         permit::CheckRequest("alice", "read", "document:report-7"),
  ///         permit::CheckRequest("alice", "delete", "document:report-7"),
  ///     });
  ///     const bool may_read = decisions[0].allowed;
  ///     const bool may_delete = decisions[1].allowed;
  ///
  /// The PDP limits the size of a request and the time for it. If a list is too long, the call
  /// throws and returns no decision, so split a long list into several calls.
  [[nodiscard]] std::vector<Decision> bulk_check(const std::vector<CheckRequest>& checks) const;

  /// Returns the objects that the user may do the action on, in the same order. `resource_of` gives
  /// the Resource of an object.
  ///
  /// It makes one bulk_check, with the same limits. `context` is that of each check, as in
  /// check().
  template <class T, class ResourceOf>
  [[nodiscard]] std::vector<T> filter_objects(const User& user, std::string_view action,
                                              const std::vector<T>& objects,
                                              const ResourceOf& resource_of,
                                              const JsonObject& context = {}) const {
    require_open();
    std::vector<Resource> resources;
    resources.reserve(objects.size());
    for (const T& object : objects) resources.push_back(resource_of(object));
    const std::vector<Decision> decisions = check_each(user, action, resources, context);
    std::vector<T> allowed;
    for (std::size_t i = 0; i < objects.size(); ++i) {
      if (decisions.at(i).allowed) allowed.push_back(objects[i]);
    }
    return allowed;
  }

  /// Returns the tenants in which the user may do the action, or an empty list. The PDP decides for
  /// each tenant, so the tenant of the resource does not matter. The list can have a tenant that
  /// the object is not in, because the PDP does not compare it with that of the stored object.
  /// `context` is that of each decision, as in check().
  ///
  /// Only the PDP container has this call. get_user_permissions works with the cloud PDP too.
  [[nodiscard]] std::vector<TenantDetails> check_in_all_tenants(
      const User& user, std::string_view action, const Resource& resource,
      const JsonObject& context = {}) const;

  /// Returns whether the user may send an HTTP request to a URL. The URL mapping rules of the
  /// environment decide which action and resource that is. The PDP denies a URL without a rule.
  /// `context` is as in check().
  ///
  /// Only the PDP container has this call. Throws std::invalid_argument for a blank method, URL or
  /// tenant.
  [[nodiscard]] bool check_url(const User& user, std::string_view http_method, std::string_view url,
                               std::string_view tenant, const JsonObject& context = {}) const;

  /// Returns the tenants in which the user has a role, or an empty list. The PDP leaves out a
  /// tenant in which the user is a member without a role, and does not count roles on single
  /// objects. `context` is merged with ClientOptions::context, as in check().
  [[nodiscard]] std::vector<TenantDetails> get_user_tenants(const User& user,
                                                            const JsonObject& context = {}) const;

  /// Returns the permissions and roles of the user by object: `__tenant:acme` for a tenant, and
  /// `document:readme` for an object. It is empty if none is found.
  ///
  /// The PDP container includes what attribute-based rules allow only if the context has
  /// `enable_abac_user_permissions` set to true, and only for the resource types of the query. Name
  /// `__tenant` there too, to keep what the roles in tenants allow. The cloud PDP never includes
  /// what attribute-based rules allow.
  ///
  /// Attribute-based rules are decided without the context here. If your own policy code makes an
  /// attribute from the context, a rule on that attribute can decide otherwise than in check().
  [[nodiscard]] std::map<std::string, ObjectPermissions> get_user_permissions(
      const UserPermissionsQuery& query) const;

  /// Returns the users who may do the action on the resource, and what allows each of them.
  ///
  /// The PDP container includes a user whom only an attribute-based rule allows if the context has
  /// `enable_abac_authorized_users` set to true. The cloud PDP never includes such a user.
  /// Attribute-based rules are decided without the context, as in get_user_permissions.
  ///
  /// Throws std::invalid_argument as check().
  [[nodiscard]] AuthorizedUsers get_authorized_users(std::string_view action,
                                                     const Resource& resource,
                                                     const JsonObject& context = {}) const;

  /// Returns one page of the role assignments that the PDP container holds. They are not a
  /// decision: use check() to allow something. The container does not say how many there are.
  /// `options` has the page and the filters, such as LocalRoleAssignmentListOptions::user.
  ///
  /// Only the PDP container has this call.
  [[nodiscard]] Page<LocalRoleAssignment> get_local_role_assignments(
      const LocalRoleAssignmentListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<LocalRoleAssignment> get_all_local_role_assignments(
      const LocalRoleAssignmentListOptions& options = {}) const;

  /// Returns the project and the environment that calls to the API act on. Without a scope in the
  /// settings, they are those of the API key, which the first call that needs them looks up and the
  /// client then keeps. Call this at the start of a program to check the key.
  [[nodiscard]] Scope get_scope() const;

  /// Returns a view: a client that shares the connections of this one, and whose calls to the API
  /// act in another scope. It sends nothing, so it does not check that the API key can reach the
  /// scope. The environment can be left out for calls that act on a project.
  ///
  /// The scope does not apply to the PDP, which decides with the data of the environment of its own
  /// API key. With ClientOptions::facts_via_pdp, the calls of the view for facts throw
  /// std::logic_error, because they would change that environment.
  ///
  /// Throws std::invalid_argument for a scope without a project, or with a key that is not one
  /// segment of a path.
  [[nodiscard]] Client with_scope(const Scope& scope) const;

  /// Returns a view that has another time limit, for calls to the API and to the PDP, and shares
  /// everything else with this client. `timeout` is the limit for a whole call, with its retries.
  /// Throws std::invalid_argument if it is not positive.
  [[nodiscard]] Client with_timeout(std::chrono::milliseconds timeout) const;

  /// Returns the requests of users for access. Early access: it can change in any version.
  [[nodiscard]] AccessRequestsService access_requests() const;
  /// Returns the service for API keys.
  [[nodiscard]] ApiKeysService api_keys() const;
  /// Returns the service for the audit logs, which record the decisions of the PDPs.
  [[nodiscard]] AuditLogsService audit_logs() const;
  /// Returns the AuthZEN Authorization API of the PDP.
  [[nodiscard]] AuthZenService auth_zen() const;
  /// Returns the service for the rules that give user sets permissions on resource sets.
  [[nodiscard]] ConditionSetRulesService condition_set_rules() const;
  /// Returns the service for condition sets, which are user sets and resource sets.
  [[nodiscard]] ConditionSetsService condition_sets() const;
  /// Returns Permit Elements: logins and the calls of a logged-in user.
  [[nodiscard]] ElementsService elements() const;
  /// Returns the configurations of Permit Elements. Early access: it can change in any version.
  [[nodiscard]] ElementsConfigsService elements_configs() const;
  /// Returns the service for the environments of a project.
  [[nodiscard]] EnvironmentsService environments() const;
  /// Returns the service for groups of users.
  [[nodiscard]] GroupsService groups() const;
  /// Returns the service for the configurations of the PDPs, and to refresh the data of PDPs.
  [[nodiscard]] PdpsService pdps() const;
  /// Returns the service for policy guards, which lock permissions in several projects. Early
  /// access: it can change in any version.
  [[nodiscard]] PolicyGuardsService policy_guards() const;
  /// Returns the service for projects.
  [[nodiscard]] ProjectsService projects() const;
  /// Returns the service for the configurations of the Permit proxy.
  [[nodiscard]] ProxyConfigsService proxy_configs() const;
  /// Returns the service for relationship tuples, which connect resource instances.
  [[nodiscard]] RelationshipTuplesService relationship_tuples() const;
  /// Returns the service for the action groups of a resource.
  [[nodiscard]] ResourceActionGroupsService resource_action_groups() const;
  /// Returns the service for the actions of a resource.
  [[nodiscard]] ResourceActionsService resource_actions() const;
  /// Returns the service for the attributes of a resource.
  [[nodiscard]] ResourceAttributesService resource_attributes() const;
  /// Returns the service for resource instances, which are the objects to protect.
  [[nodiscard]] ResourceInstancesService resource_instances() const;
  /// Returns the service for the relations between resources.
  [[nodiscard]] ResourceRelationsService resource_relations() const;
  /// Returns the service for the roles of a resource and their derivations.
  [[nodiscard]] ResourceRolesService resource_roles() const;
  /// Returns the service for resources, which are the types of objects to protect.
  [[nodiscard]] ResourcesService resources() const;
  /// Returns the service for role assignments, which give users their roles.
  [[nodiscard]] RoleAssignmentsService role_assignments() const;
  /// Returns the service for tenant roles.
  [[nodiscard]] RolesService roles() const;
  /// Returns the service for tenants and the users in them.
  [[nodiscard]] TenantsService tenants() const;
  /// Returns the service for the attributes that users can have.
  [[nodiscard]] UserAttributesService user_attributes() const;
  /// Returns the service for user invites.
  [[nodiscard]] UserInvitesService user_invites() const;
  /// Returns the service for users.
  [[nodiscard]] UsersService users() const;

  /// Ends the calls that are running, also in other threads, and closes the connections. A running
  /// call throws ConnectionError, and a later one std::logic_error. A second close() does nothing.
  ///
  /// On a view it ends only the calls of that view, and closes no connection that another call can
  /// use. So a view is the way to cancel a call.
  void close() const noexcept;

  /// Prints the addresses of the API and the PDP, and no key.
  friend std::ostream& operator<<(std::ostream& out, const Client& client);

 private:
  explicit Client(std::shared_ptr<detail::ClientState> state) : state_(std::move(state)) {}

  /// Throws std::logic_error if the client is closed.
  void require_open() const;
  /// Makes the bulk check of filter_objects. It refuses a blank user or action also without a
  /// resource.
  [[nodiscard]] std::vector<Decision> check_each(const User& user, std::string_view action,
                                                 const std::vector<Resource>& resources,
                                                 const JsonObject& context) const;

  std::shared_ptr<detail::ClientState> state_;
};

}  // namespace permit

#endif  // PERMIT_CLIENT_H
