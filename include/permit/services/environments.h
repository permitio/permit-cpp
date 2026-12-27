#ifndef PERMIT_SERVICES_ENVIRONMENTS_H
#define PERMIT_SERVICES_ENVIRONMENTS_H

#include <chrono>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The environments of a project. The scope of the client does not matter here: each method takes
/// the project and the environment that it acts on.
///
/// An API key of the organization works for every project, and the key of a project for the
/// environments of that project. The key of an environment works only for that environment, and
/// cannot create or copy one. A change needs a key with write or admin access.
///
/// The methods take the key or the ID of the project, and of the environment. They throw
/// std::invalid_argument, and send nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class EnvironmentsService {
 public:
  /// Returns one page of the environments of a project, without a total count. The page is empty if
  /// there is no such project, and leaves out the environments that the API key may not read.
  /// `options` says which page to read, and how many items it has.
  [[nodiscard]] Page<EnvironmentRead> list(std::string_view project,
                                           const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  /// `project` is the key or the ID of the project, as in list().
  [[nodiscard]] Paged<EnvironmentRead> all(std::string_view project,
                                           const ListOptions& options = {}) const;

  /// Returns an environment. Throws NotFoundError if there is no such environment. `project` and
  /// `environment` are the keys or the IDs.
  [[nodiscard]] EnvironmentRead get(std::string_view project, std::string_view environment) const;

  /// Creates an environment, and returns the environment as the API stored it.
  ///
  /// Throws ConflictError if the project already has an environment with this key. Throws
  /// ForbiddenError if the API key may not create environments in the project. Throws NotFoundError
  /// if there is no such project.
  EnvironmentRead create(std::string_view project, const EnvironmentCreate& environment) const;

  /// Changes an environment, and returns the environment after the change. Fields that are not set
  /// stay as they are, and `nullptr` clears a field.
  ///
  /// `project` and `environment` are the keys or the IDs.
  ///
  /// Throws NotFoundError if there is no such environment. Throws ForbiddenError if the API key may
  /// not change it, or if a policy guard protects it.
  EnvironmentRead update(std::string_view project, std::string_view environment,
                         const EnvironmentUpdate& changes) const;

  /// Deletes an environment with all its data. `project` and `environment` are the keys or the IDs.
  ///
  /// Throws NotFoundError if there is no such environment, unless an earlier attempt of this call
  /// may have deleted it. Throws ForbiddenError if the API key may not delete it, or if a policy
  /// guard protects it.
  void remove(std::string_view project, std::string_view environment) const;

  /// Returns an environment with its PDPs and its statistics, such as the number of users. The PDPs
  /// come without their API keys: ApiKeysService::get_environment_key returns the key of the
  /// environment.
  ///
  /// `project` and `environment` are the keys or the IDs.
  ///
  /// Throws NotFoundError if there is no such environment. Throws ForbiddenError if the API key may
  /// not change the environment, which this call needs although it changes nothing.
  [[nodiscard]] EnvironmentWithStatistics stats(std::string_view project,
                                                std::string_view environment) const;

  /// Copies an environment into a new or an existing environment of the same project, waits for the
  /// end of the copy, and returns the environment that was copied into. `copy` names that one.
  ///
  /// A copy can take longer than the time limit of the client. The call then throws TimeoutError,
  /// and the copy may still end. start_copy() does not have this limit.
  ///
  /// It copies the policy: resources, roles, condition sets and their rules, relations and role
  /// derivations. Without EnvironmentCopy::scope it copies all of them. It does not copy users,
  /// tenants or role assignments.
  ///
  /// A copy into an existing environment with EnvironmentCopyConflictStrategy::overwrite cannot be
  /// undone. Objects with the same key get the values of the source. In the resources that it
  /// copies, it also deletes what only the target has: attributes, actions with the permissions and
  /// rules on them, and relations between these resources with their relationship tuples and role
  /// derivations. Of the roles and condition sets that it copies, it deletes each permission on
  /// these resources, and each rule between these sets, that the source does not have. A built-in
  /// resource such as `__user` keeps its own, unless the scope names it. Resources and roles that
  /// only the target has stay. So do condition sets, unless
  /// EnvironmentCopy::delete_target_only_condition_sets is true, which works with both strategies.
  ///
  /// The default strategy, EnvironmentCopyConflictStrategy::fail, changes nothing if it finds a
  /// conflict. It does not copy custom policy files into an existing environment. A role that both
  /// environments have is not a conflict by itself. It gets the name and the description of the
  /// source, and each permission that only the source has, so its users in the target can do more
  /// than before. It is a conflict if its attributes have other values, or if it would lose a
  /// permission.
  ///
  /// Throws ConflictError if the strategy is `fail` and the target has a resource, a relation or a
  /// condition set of the copy, or a role that is a conflict, or for another conflict that the
  /// message names. Throws ForbiddenError if the API key may not copy, or if a policy guard
  /// protects an object that the copy would change. Throws NotFoundError if one of the environments
  /// does not exist.
  EnvironmentRead copy(std::string_view project, std::string_view environment,
                       const EnvironmentCopy& copy) const;

  /// Starts a copy as copy() does, which says what an existing target loses, and returns its task
  /// without waiting for the end. Read the result until the status is no longer `processing`:
  ///
  ///     const permit::EnvironmentsService environments = client.environments();
  ///     permit::EnvironmentCopyTarget target;
  ///     target.new_environment = permit::EnvironmentCreate("test", "Test");
  ///     auto task =
  ///         environments.start_copy("shop", "staging", permit::EnvironmentCopy(target));
  ///     while (task.status == permit::TaskStatus::processing) {
  ///       task = environments.get_copy_result("shop", "staging", task.task_id,
  ///                                           std::chrono::seconds(20));
  ///     }
  ///
  /// `project` and `environment` name the environment to copy from, and `copy` names the one to
  /// copy into.
  ///
  /// With `wait`, the API answers when the copy ends or this time is over. It is at most 60
  /// seconds, and the time limit of the call is longer by it.
  ///
  /// A copy that failed does not throw: the task has the status TaskStatus::failure and the error.
  ///
  /// Throws std::invalid_argument if the wait is negative or longer than 60 seconds. Throws
  /// NotFoundError if one of the environments does not exist.
  TaskResultEnvironmentRead start_copy(
      std::string_view project, std::string_view environment, const EnvironmentCopy& copy,
      std::optional<std::chrono::milliseconds> wait = std::nullopt) const;

  /// Returns how far a copy is. It takes the environment that the copy was started from, and the
  /// TaskResultEnvironmentRead::task_id that start_copy() returned.
  ///
  /// `project` and `environment` are those that start_copy() took.
  ///
  /// With `wait`, the API answers when the copy ends or this time is over. It is at most 60
  /// seconds, and the time limit of the call is longer by it.
  ///
  /// A copy that failed does not throw: the task has the status TaskStatus::failure and the error.
  ///
  /// Throws std::invalid_argument if the wait is negative or longer than 60 seconds. Throws
  /// NotFoundError if this environment has no such task. The API keeps a task for a limited time.
  [[nodiscard]] TaskResultEnvironmentRead get_copy_result(
      std::string_view project, std::string_view environment, std::string_view task_id,
      std::optional<std::chrono::milliseconds> wait = std::nullopt) const;

 private:
  friend class Client;
  explicit EnvironmentsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ENVIRONMENTS_H
