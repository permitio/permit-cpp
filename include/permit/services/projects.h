#ifndef PERMIT_SERVICES_PROJECTS_H
#define PERMIT_SERVICES_PROJECTS_H

#include <memory>
#include <utility>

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
class ProjectsService {
 private:
  friend class Client;
  explicit ProjectsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_PROJECTS_H
