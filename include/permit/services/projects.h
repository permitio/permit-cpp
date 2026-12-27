#ifndef PERMIT_SERVICES_PROJECTS_H
#define PERMIT_SERVICES_PROJECTS_H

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

/// The projects of the organization that the API key belongs to. The scope of the client does not
/// matter here: each method takes the project that it acts on.
///
/// An API key of the organization works for every project. The key of a project or an environment
/// reads only its own project, and cannot create one. A change needs a key with write or admin
/// access to the project.
///
/// A method that acts on one project takes the key or the ID of the project. It throws
/// std::invalid_argument, and sends nothing, for a text that cannot be one, such as a blank text or
/// one with a slash.
class ProjectsService {
 public:
  /// Returns one page of the projects that the API key may read, without a total count. `options`
  /// says which page to read, and how many items it has.
  [[nodiscard]] Page<ProjectRead> list(const ListOptions& options = {}) const;
  /// Returns all projects that the API key may read, from the page of the options on. Only a loop
  /// over them sends requests.
  [[nodiscard]] Paged<ProjectRead> all(const ListOptions& options = {}) const;

  /// Returns a project. Throws NotFoundError if there is no such project.
  [[nodiscard]] ProjectRead get(std::string_view project) const;

  /// Creates a project, and returns the project as the API stored it. This needs an API key of the
  /// organization.
  ///
  /// The project starts with a development and a production environment, unless
  /// ProjectCreate::initial_environments names others. With an empty list it has none.
  ///
  /// Throws ConflictError if there is already a project with this key. Throws ForbiddenError if the
  /// API key may not create projects.
  ProjectRead create(const ProjectCreate& project) const;

  /// Changes a project, and returns the project after the change. Fields that are not set stay as
  /// they are, and `nullptr` clears a field.
  ///
  /// Throws NotFoundError if there is no such project.
  ProjectRead update(std::string_view project, const ProjectUpdate& changes) const;

  /// Deletes a project with its environments and all their data.
  ///
  /// Throws NotFoundError if there is no such project, unless an earlier attempt of this call may
  /// have deleted it. Throws ForbiddenError if the API key may not delete it, or if a policy guard
  /// protects one of its environments.
  void remove(std::string_view project) const;

 private:
  friend class Client;
  explicit ProjectsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PROJECTS_H
