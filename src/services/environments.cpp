#include <permit/services/environments.h>

#include <stdexcept>
#include <string>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

/// Makes the call of a route that copies an environment.
Call copy_call(const Route& route, std::string_view project, std::string_view environment,
               const EnvironmentCopy& copy) {
  Call call = Call::to_api(route, {project, environment});
  call.body = Codec<EnvironmentCopy>::write(copy);
  return call;
}

/// Lets the API wait for the end of a copy before it answers.
void add_wait(Call& call, std::optional<std::chrono::milliseconds> wait) {
  using std::chrono::seconds;
  if (!wait) return;
  if (*wait < seconds(0) || *wait > seconds(60)) {
    throw std::invalid_argument(std::string(call.route.operation) +
                                ": wait is not between 0 and 60 seconds");
  }
  call.query.add("wait", detail::seconds_text(*wait));
  call.server_wait = *wait;
}

}  // namespace

Page<EnvironmentRead> EnvironmentsService::list(std::string_view project,
                                                const ListOptions& options) const {
  return api_->list<EnvironmentRead>(Call::to_api(routes::list_environments, {project}), options);
}

Paged<EnvironmentRead> EnvironmentsService::all(std::string_view project,
                                                const ListOptions& options) const {
  return api_->all<EnvironmentRead>(Call::to_api(routes::list_environments, {project}), options);
}

EnvironmentRead EnvironmentsService::get(std::string_view project,
                                         std::string_view environment) const {
  return api_->read<EnvironmentRead>(Call::to_api(routes::get_environment, {project, environment}));
}

EnvironmentRead EnvironmentsService::create(std::string_view project,
                                            const EnvironmentCreate& environment) const {
  Call call = Call::to_api(routes::create_environment, {project});
  call.body = Codec<EnvironmentCreate>::write(environment);
  return api_->read<EnvironmentRead>(call);
}

EnvironmentRead EnvironmentsService::update(std::string_view project, std::string_view environment,
                                            const EnvironmentUpdate& changes) const {
  Call call = Call::to_api(routes::update_environment, {project, environment});
  call.body = Codec<EnvironmentUpdate>::write(changes);
  return api_->read<EnvironmentRead>(call);
}

void EnvironmentsService::remove(std::string_view project, std::string_view environment) const {
  api_->run(Call::to_api(routes::delete_environment, {project, environment}));
}

EnvironmentWithStatistics EnvironmentsService::stats(std::string_view project,
                                                     std::string_view environment) const {
  return api_->read<EnvironmentWithStatistics>(
      Call::to_api(routes::stats_environments, {project, environment}));
}

EnvironmentRead EnvironmentsService::copy(std::string_view project, std::string_view environment,
                                          const EnvironmentCopy& copy) const {
  return api_->read<EnvironmentRead>(
      copy_call(routes::copy_environment, project, environment, copy));
}

TaskResultEnvironmentRead EnvironmentsService::start_copy(
    std::string_view project, std::string_view environment, const EnvironmentCopy& copy,
    std::optional<std::chrono::milliseconds> wait) const {
  api_->require_open();
  Call call = copy_call(routes::copy_environment_async, project, environment, copy);
  add_wait(call, wait);
  return api_->read<TaskResultEnvironmentRead>(call);
}

TaskResultEnvironmentRead EnvironmentsService::get_copy_result(
    std::string_view project, std::string_view environment, std::string_view task_id,
    std::optional<std::chrono::milliseconds> wait) const {
  api_->require_open();
  Call call =
      Call::to_api(routes::get_copy_environment_async_result, {project, environment, task_id});
  add_wait(call, wait);
  return api_->read<TaskResultEnvironmentRead>(call);
}

}  // namespace permit
