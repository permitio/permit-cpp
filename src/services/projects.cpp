#include <permit/services/projects.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

Page<ProjectRead> ProjectsService::list(const ListOptions& options) const {
  return api_->list<ProjectRead>(Call::to_api(routes::list_projects), options);
}

Paged<ProjectRead> ProjectsService::all(const ListOptions& options) const {
  return api_->all<ProjectRead>(Call::to_api(routes::list_projects), options);
}

ProjectRead ProjectsService::get(std::string_view project) const {
  return api_->read<ProjectRead>(Call::to_api(routes::get_project, {project}));
}

ProjectRead ProjectsService::create(const ProjectCreate& project) const {
  Call call = Call::to_api(routes::create_project);
  call.body = Codec<ProjectCreate>::write(project);
  return api_->read<ProjectRead>(call);
}

ProjectRead ProjectsService::update(std::string_view project, const ProjectUpdate& changes) const {
  Call call = Call::to_api(routes::update_project, {project});
  call.body = Codec<ProjectUpdate>::write(changes);
  return api_->read<ProjectRead>(call);
}

void ProjectsService::remove(std::string_view project) const {
  api_->run(Call::to_api(routes::delete_project, {project}));
}

}  // namespace permit
