#include <permit/services/elements.h>

#include <initializer_list>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"
#include "services/approval.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

/// Makes the call of a logged-in user, with their token in place of the API key.
Call as_user(const Route& route, const Secret& elements_token,
             std::initializer_list<std::string_view> keys) {
  Call call = Call::in_scope(route, keys);
  call.bearer = elements_token;
  return call;
}

Call list_call(std::string_view config, const Secret& elements_token,
               const ElementsAccessRequestListOptions& options) {
  Call call = as_user(routes::list_elements_access_requests, elements_token, {config});
  call.query.add_key("resource", options.resource)
      .add_key("resource_instance_id", options.resource_instance)
      .add_key("role", options.role);
  if (options.status) call.query.add_key("status", options.status->value());
  call.query.add_key("tenant", options.tenant);
  return call;
}

}  // namespace

ElementsLogin ElementsService::login_as(std::string_view user, std::string_view tenant) const {
  Call call = Call::to_api(routes::elements_login_as);
  call.body = JsonObject{{"tenant_id", tenant}, {"user_id", user}};
  return api_->read<ElementsLogin>(call);
}

Page<AccessRequestListItem> ElementsService::list_access_requests(
    std::string_view config, const Secret& elements_token,
    const ElementsAccessRequestListOptions& options) const {
  api_->require_open();
  return api_->list<AccessRequestListItem>(list_call(config, elements_token, options),
                                           detail::paging(options));
}

Paged<AccessRequestListItem> ElementsService::all_access_requests(
    std::string_view config, const Secret& elements_token,
    const ElementsAccessRequestListOptions& options) const {
  api_->require_open();
  return api_->all<AccessRequestListItem>(list_call(config, elements_token, options),
                                          detail::paging(options));
}

AccessRequestRead ElementsService::get_access_request(std::string_view config,
                                                      const Secret& elements_token,
                                                      std::string_view request) const {
  return api_->read<AccessRequestRead>(
      as_user(routes::get_elements_access_request, elements_token, {config, request}));
}

AccessRequestRead ElementsService::create_access_request(
    std::string_view config, const Secret& elements_token,
    const AccessRequestUserCreate& request) const {
  Call call = as_user(routes::create_elements_access_request, elements_token, {config});
  call.body = Codec<AccessRequestUserCreate>::write(request);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead ElementsService::approve_access_request(std::string_view config,
                                                          const Secret& elements_token,
                                                          std::string_view request,
                                                          const AccessRequestReview& review) const {
  api_->require_open();
  Call call = as_user(routes::approve_elements_access_request, elements_token, {config, request});
  call.body = detail::approval(call.route.operation, review);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead ElementsService::deny_access_request(
    std::string_view config, const Secret& elements_token, std::string_view request,
    const AccessRequestReviewDeny& review) const {
  Call call = as_user(routes::deny_elements_access_request, elements_token, {config, request});
  call.body = Codec<AccessRequestReviewDeny>::write(review);
  return api_->read<AccessRequestRead>(call);
}

AccessRequestRead ElementsService::cancel_access_request(std::string_view config,
                                                         const Secret& elements_token,
                                                         std::string_view request) const {
  return api_->read<AccessRequestRead>(
      as_user(routes::cancel_elements_access_request, elements_token, {config, request}));
}

AccessRequestRead ElementsService::update_access_request_reviewer(
    std::string_view config, const Secret& elements_token, std::string_view request,
    const AccessRequestReview& review) const {
  Call call =
      as_user(routes::update_elements_access_request_reviewer, elements_token, {config, request});
  call.body = Codec<AccessRequestReview>::write(review);
  return api_->read<AccessRequestRead>(call);
}

Page<OperationApprovalListItem> ElementsService::list_operation_approvals(
    std::string_view config, const Secret& elements_token,
    const OperationApprovalListOptions& options) const {
  api_->require_open();
  Call call = as_user(routes::list_operation_approvals, elements_token, {config});
  call.query.add_key("resource", options.resource)
      .add_key("resource_instance", options.resource_instance);
  if (options.status) call.query.add_key("status", options.status->value());
  return api_->list<OperationApprovalListItem>(std::move(call), detail::paging(options));
}

OperationApprovalRead ElementsService::get_operation_approval(std::string_view config,
                                                              const Secret& elements_token,
                                                              std::string_view approval) const {
  return api_->read<OperationApprovalRead>(
      as_user(routes::get_operation_approval, elements_token, {config, approval}));
}

OperationApprovalRead ElementsService::create_operation_approval(
    std::string_view config, const Secret& elements_token,
    const OperationApprovalUserCreate& approval) const {
  Call call = as_user(routes::create_operation_approval, elements_token, {config});
  call.body = Codec<OperationApprovalUserCreate>::write(approval);
  return api_->read<OperationApprovalRead>(call);
}

OperationApprovalRead ElementsService::approve_operation_approval(
    std::string_view config, const Secret& elements_token, std::string_view approval,
    const OperationApprovalReview& review) const {
  Call call = as_user(routes::approve_operation_approval, elements_token, {config, approval});
  call.body = Codec<OperationApprovalReview>::write(review);
  return api_->read<OperationApprovalRead>(call);
}

OperationApprovalRead ElementsService::deny_operation_approval(
    std::string_view config, const Secret& elements_token, std::string_view approval,
    const OperationApprovalReview& review) const {
  Call call = as_user(routes::deny_operation_approval, elements_token, {config, approval});
  call.body = Codec<OperationApprovalReview>::write(review);
  return api_->read<OperationApprovalRead>(call);
}

OperationApprovalRead ElementsService::cancel_operation_approval(std::string_view config,
                                                                 const Secret& elements_token,
                                                                 std::string_view approval) const {
  return api_->read<OperationApprovalRead>(
      as_user(routes::cancel_operation_approval, elements_token, {config, approval}));
}

OperationApprovalRead ElementsService::update_operation_approval_reviewer(
    std::string_view config, const Secret& elements_token, std::string_view approval,
    const OperationApprovalReview& review) const {
  Call call =
      as_user(routes::update_operation_approval_reviewer, elements_token, {config, approval});
  call.body = Codec<OperationApprovalReview>::write(review);
  return api_->read<OperationApprovalRead>(call);
}

}  // namespace permit
