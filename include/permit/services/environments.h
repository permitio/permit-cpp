#ifndef PERMIT_SERVICES_ENVIRONMENTS_H
#define PERMIT_SERVICES_ENVIRONMENTS_H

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

/// The environments of a project. The scope of the client does not matter here: each method takes
/// the project and the environment that it acts on.
///
/// An API key of the organization works for every project, and the key of a project for the
/// environments of that project. The key of an environment works only for that environment, and
/// cannot create or copy one. A change needs a key with write or admin access.
class EnvironmentsService {
 public:
  /// Returns one page of the environments of a project, without a total count. The page is empty if
  /// there is no such project, and leaves out the environments that the API key may not read.
  [[nodiscard]] Page<EnvironmentRead> list(std::string_view project,
                                           const ListOptions& options = {}) const;
  /// Returns all of them, from the page of the options on. Only a loop over them sends requests.
  [[nodiscard]] Paged<EnvironmentRead> all(std::string_view project,
                                           const ListOptions& options = {}) const;

 private:
  friend class Client;
  explicit EnvironmentsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ENVIRONMENTS_H
