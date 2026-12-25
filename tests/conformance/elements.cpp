#include <permit/services/elements.h>

#include <string>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ElementsAccessRequestListOptions access_request_options(Arguments& args) {
  ElementsAccessRequestListOptions options;
  args.paging(options);
  args.query("status", options.status);
  args.query("tenant", options.tenant);
  args.query("role", options.role);
  args.query("resource", options.resource);
  args.query("resource_instance_id", options.resource_instance);
  return options;
}

OperationApprovalListOptions operation_approval_options(Arguments& args) {
  OperationApprovalListOptions options;
  args.paging(options);
  args.query("status", options.status);
  args.query("resource", options.resource);
  args.query("resource_instance", options.resource_instance);
  return options;
}

void add_access_requests_of_the_user(Calls& calls) {
  calls.add_list(
      "elements.listAccessRequests",
      [](const Handle& handle, Arguments& args) {
        return handle.client().elements().list_access_requests(
            args.path("elements_config_id"), args.token(), access_request_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().elements().all_access_requests(
            args.path("elements_config_id"), args.token(), access_request_options(args));
      });
  calls.add("elements.getAccessRequest", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().get_access_request(
        args.path("elements_config_id"), args.token(), args.path("access_request_id"));
  });
  calls.add("elements.createAccessRequest", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().create_access_request(
        args.path("elements_config_id"), args.token(), args.body<AccessRequestUserCreate>());
  });
  calls.add("elements.approveAccessRequest", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().approve_access_request(
        args.path("elements_config_id"), args.token(), args.path("access_request_id"),
        args.body<AccessRequestReview>());
  });
  calls.add("elements.denyAccessRequest", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().deny_access_request(
        args.path("elements_config_id"), args.token(), args.path("access_request_id"),
        args.body<AccessRequestReviewDeny>());
  });
  calls.add("elements.cancelAccessRequest", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().cancel_access_request(
        args.path("elements_config_id"), args.token(), args.path("access_request_id"));
  });
  calls.add("elements.updateAccessRequestReviewer", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().update_access_request_reviewer(
        args.path("elements_config_id"), args.token(), args.path("access_request_id"),
        args.body<AccessRequestReview>());
  });
}

void add_operation_approvals(Calls& calls) {
  calls.add("elements.listOperationApprovals", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().list_operation_approvals(
        args.path("elements_config_id"), args.token(), operation_approval_options(args));
  });
  calls.add("elements.getOperationApproval", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().get_operation_approval(
        args.path("elements_config_id"), args.token(), args.path("operation_approval_id"));
  });
  calls.add("elements.createOperationApproval", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().create_operation_approval(
        args.path("elements_config_id"), args.token(), args.body<OperationApprovalUserCreate>());
  });
  calls.add("elements.approveOperationApproval", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().approve_operation_approval(
        args.path("elements_config_id"), args.token(), args.path("operation_approval_id"),
        args.body<OperationApprovalReview>());
  });
  calls.add("elements.denyOperationApproval", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().deny_operation_approval(
        args.path("elements_config_id"), args.token(), args.path("operation_approval_id"),
        args.body<OperationApprovalReview>());
  });
  calls.add("elements.cancelOperationApproval", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().cancel_operation_approval(
        args.path("elements_config_id"), args.token(), args.path("operation_approval_id"));
  });
  calls.add("elements.updateOperationApprovalReviewer", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().update_operation_approval_reviewer(
        args.path("elements_config_id"), args.token(), args.path("operation_approval_id"),
        args.body<OperationApprovalReview>());
  });
}

}  // namespace

void add_elements(Calls& calls) {
  calls.add("elements.loginAs", [](const Handle& handle, Arguments& args) {
    return handle.client().elements().login_as(args.body<std::string>("user_id"),
                                               args.body<std::string>("tenant_id"));
  });
  add_access_requests_of_the_user(calls);
  add_operation_approvals(calls);
}

}  // namespace permit::test
