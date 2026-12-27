#include <permit/services/access_requests.h>

#include <stdexcept>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "services/approval.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(std::string_view config, std::string_view user, std::string_view tenant,
               const AccessRequestListOptions& options) {
  Call call = Call::in_scope(routes::list_access_requests, {config, user, tenant});
  call.query.add_key("resource", options.resource)
      .add_key("resource_instance_id", options.resource_instance)
      .add_key("role", options.role);
  if (options.status) call.query.add_key("status", options.status->value());
  return call;
}

}  // namespace

Json detail::approval(std::string_view operation, const AccessRequestReview& review) {
  if (review.role.is_set()) {
    throw std::invalid_argument(std::string(operation).append(
        ": the review has a role, and approving gives the role of the request. Change that first "
        "with ElementsService::update_access_request_reviewer"));
  }
  return Codec<AccessRequestReview>::write(review);
}

Page<AccessRequestListItem> AccessRequestsService::list(
    std::string_view config, std::string_view user, std::string_view tenant,
    const AccessRequestListOptions& options) const {
  api_->require_open();
  return api_->list<AccessRequestListItem>(list_call(config, user, tenant, options),
                                           detail::paging(options));
}

Paged<AccessRequestListItem> AccessRequestsService::all(
    std::string_view config, std::string_view user, std::string_view tenant,
    const AccessRequestListOptions& options) const {
  api_->require_open();
  return api_->all<AccessRequestListItem>(list_call(config, user, tenant, options),
                                          detail::paging(options));
}

AccessRequestRead AccessRequestsService::get(std::string_view config, std::string_view user,
                                             std::string_view tenant,
                                             std::string_view request) const {
  return api_->read<AccessRequestRead>(
      Call::in_scope(routes::get_access_request, {config, user, tenant, request}));
}

AccessRequestRead AccessRequestsService::create(std::string_view config, std::string_view user,
                                                std::string_view tenant,
                                                const AccessRequestUserCreate& request) const {
  Call call = Call::in_scope(routes::create_access_request, {config, user, tenant});
  call.body = Codec<AccessRequestUserCreate>::write(request);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead AccessRequestsService::approve(std::string_view config, std::string_view user,
                                                 std::string_view tenant, std::string_view request,
                                                 const AccessRequestReview& review) const {
  api_->require_open();
  Call call = Call::in_scope(routes::approve_access_request, {config, user, tenant, request});
  call.body = detail::approval(call.route.operation, review);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead AccessRequestsService::deny(std::string_view config, std::string_view user,
                                              std::string_view tenant, std::string_view request,
                                              const AccessRequestReviewDeny& review) const {
  Call call = Call::in_scope(routes::deny_access_request, {config, user, tenant, request});
  call.body = Codec<AccessRequestReviewDeny>::write(review);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead AccessRequestsService::cancel(std::string_view config, std::string_view user,
                                                std::string_view tenant,
                                                std::string_view request) const {
  return api_->read<AccessRequestRead>(
      Call::in_scope(routes::cancel_access_request, {config, user, tenant, request}));
}

AccessRequestRead AccessRequestsService::update_reviewer(std::string_view config,
                                                         std::string_view user,
                                                         std::string_view tenant,
                                                         std::string_view request,
                                                         const AccessRequestReview& review) const {
  Call call =
      Call::in_scope(routes::update_access_request_reviewer, {config, user, tenant, request});
  call.body = Codec<AccessRequestReview>::write(review);
  return api_->read<AccessRequestRead>(call);
}

}  // namespace permit
