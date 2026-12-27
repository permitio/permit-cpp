#ifndef PERMIT_SERVICES_POLICY_GUARDS_H
#define PERMIT_SERVICES_POLICY_GUARDS_H

#include <chrono>
#include <memory>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// Policy guards, which set permissions for several projects at once and lock them there. A guard
/// scope names the projects, and its rules are the permissions.
///
/// Guards belong to the organization of the API key. The project and the environment of the client
/// do not apply. The calls need an API key of the organization with admin access. With the key of a
/// project or an environment, list_scopes() and all_scopes() give no scopes and no error, also when
/// there is one. The other calls then throw ForbiddenError or NotFoundError.
///
/// A method that acts on one guard scope takes its key or ID. It throws std::invalid_argument, and
/// sends nothing, for a text that cannot be one, such as a blank text or one with a slash.
///
/// Early access: it can change in any version.
class PolicyGuardsService {
 public:
  /// Returns one page of the guard scopes. `options` says which page to read, and how many items it
  /// has.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<PolicyGuardScopeRead> list_scopes(const ListOptions& options = {}) const;
  /// Returns all guard scopes, from the page of the options on. Only a loop over them sends
  /// requests.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<PolicyGuardScopeRead> all_scopes(const ListOptions& options = {}) const;

  /// Returns a guard scope. Throws NotFoundError if there is no such guard scope.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] PolicyGuardScopeRead get_scope(std::string_view scope) const;

  /// Creates a guard scope, and returns it as the API stored it. An organization has at most one.
  ///
  /// Throws ConflictError if the organization already has a guard scope. Throws NotFoundError if
  /// there is no such project.
  ///
  /// Early access: it can change in any version.
  PolicyGuardScopeRead create_scope(const PolicyGuardScopeCreate& scope) const;

  /// Deletes a guard scope. After this, no project of the organization is guarded. The permissions
  /// that its rules gave stay in the projects, see delete_rule().
  ///
  /// Throws NotFoundError if there is no such guard scope, unless an earlier attempt of this call
  /// may have deleted it.
  ///
  /// Early access: it can change in any version.
  void delete_scope(std::string_view scope) const;

  /// Adds a project to a guard scope. The API does this in a task, and this returns the task, with
  /// the guard scope if it is done. That guard scope does not have its projects: get_scope() gives
  /// them.
  ///
  /// Check TaskResultPolicyGuardScopeRead::status: a task that failed, or is not done when the wait
  /// ends, does not throw.
  ///
  /// `wait` is how long the API waits for the task, at most 60 seconds. With 0 it replies at once.
  /// The time limit of the call is longer by this time.
  ///
  /// Throws std::invalid_argument if the wait is negative or longer than 60 seconds. Throws
  /// ConflictError if the guard scope already has the project. Throws NotFoundError if there is no
  /// such guard scope or project.
  ///
  /// Early access: it can change in any version.
  TaskResultPolicyGuardScopeRead associate_project(std::string_view scope,
                                                   const PolicyGuardScopeAssociate& project,
                                                   std::chrono::milliseconds wait) const;

  /// Removes a project from a guard scope. The permissions that the rules gave stay in the project,
  /// see delete_rule().
  ///
  /// Throws NotFoundError if there is no such guard scope or project, also if an earlier attempt of
  /// this call may have removed the project.
  ///
  /// Early access: it can change in any version.
  void disassociate_project(std::string_view scope, const PolicyGuardScopeAssociate& project) const;

  /// Returns one page of the rules of a guard scope. Throws NotFoundError if there is no such guard
  /// scope. `options` says which page to read, and how many items it has.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<PolicyGuardRuleRead> list_rules(std::string_view scope,
                                                     const ListOptions& options = {}) const;
  /// Returns all rules of a guard scope, from the page of the options on. Only a loop over them
  /// sends requests.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<PolicyGuardRuleRead> all_rules(std::string_view scope,
                                                     const ListOptions& options = {}) const;

  /// Creates a rule, which allows or denies a permission in every project of the guard scope and
  /// locks it there. The API does this in a task, and this returns the task, with the guard scope
  /// if it is done. That guard scope does not have its projects: get_scope() gives them.
  ///
  /// Check TaskResultPolicyGuardScopeRead::status: a task that failed, or is not done when the wait
  /// ends, does not throw.
  ///
  /// Permit applies the rule to the environments in a background task, which can end after the
  /// reply. Before you rely on the rule, check that the permission is as you want it in each
  /// environment of the projects, for example with RolesService::get for a role or with
  /// ConditionSetRulesService::list for a user set.
  ///
  /// The rule needs a role or a user set, not both, also if it has a resource set. Use only
  /// letters, digits, `-` and `_` in its keys and in the names of its attributes. Give the name of
  /// an attribute alone, without `user.` or `resource.` before it, as PolicyGuardConditionSet says.
  ///
  /// `wait` is how long the API waits for the task, at most 60 seconds. With 0 it replies at once.
  /// The time limit of the call is longer by this time.
  ///
  /// Throws std::invalid_argument if the wait is negative or longer than 60 seconds. Throws
  /// ConflictError if the scope already has this rule, also with another `is_allowed`, or one that
  /// only has a set more: delete that rule first. Throws NotFoundError if there is no such guard
  /// scope.
  ///
  /// Early access: it can change in any version.
  TaskResultPolicyGuardScopeRead create_rule(std::string_view scope,
                                             const PolicyGuardRuleCreate& rule,
                                             std::chrono::milliseconds wait) const;

  /// Deletes the rule for a permission. Name the role, or both the user set and the resource set,
  /// as the rule has them. If a set is left out, the API can delete a rule that has one.
  ///
  /// This does not undo what the rule did. A permission that it gave stays in the projects. To take
  /// it away, use RolesService::remove_permissions or ConditionSetRulesService::remove in each
  /// environment.
  ///
  /// Throws NotFoundError if there is no such guard scope or rule, also if an earlier attempt of
  /// this call may have deleted the rule.
  ///
  /// Early access: it can change in any version.
  void delete_rule(std::string_view scope, const PolicyGuardRuleItem& rule) const;

 private:
  friend class Client;
  explicit PolicyGuardsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_POLICY_GUARDS_H
