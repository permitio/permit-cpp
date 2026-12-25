#include <permit/services/environments.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
namespace routes = detail::routes;

}  // namespace

Page<EnvironmentRead> EnvironmentsService::list(std::string_view project,
                                                const ListOptions& options) const {
  return api_->list<EnvironmentRead>(Call::to_api(routes::list_environments, {project}), options);
}

Paged<EnvironmentRead> EnvironmentsService::all(std::string_view project,
                                                const ListOptions& options) const {
  return api_->all<EnvironmentRead>(Call::to_api(routes::list_environments, {project}), options);
}

}  // namespace permit
