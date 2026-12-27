#include <permit/services/access_requests.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

AccessRequestListOptions list_options(Arguments& args) {
  AccessRequestListOptions options;
  args.paging(options);
  args.query("status", options.status);
  args.query("role", options.role);
  args.query("resource", options.resource);
  args.query("resource_instance_id", options.resource_instance);
  return options;
}

}  // namespace

void add_access_requests(Calls& calls) {
  calls.add_list(
      "accessRequests.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().access_requests().list(args.path("elements_config_id"),
                                                      args.path("user_id"), args.path("tenant_id"),
                                                      list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().access_requests().all(args.path("elements_config_id"),
                                                     args.path("user_id"), args.path("tenant_id"),
                                                     list_options(args));
      });
  calls.add("accessRequests.get", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().get(args.path("elements_config_id"),
                                                 args.path("user_id"), args.path("tenant_id"),
                                                 args.path("access_request_id"));
  });
  calls.add("accessRequests.create", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().create(args.path("elements_config_id"),
                                                    args.path("user_id"), args.path("tenant_id"),
                                                    args.body<AccessRequestUserCreate>());
  });
  calls.add("accessRequests.approve", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().approve(
        args.path("elements_config_id"), args.path("user_id"), args.path("tenant_id"),
        args.path("access_request_id"), args.body<AccessRequestReview>());
  });
  calls.add("accessRequests.deny", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().deny(
        args.path("elements_config_id"), args.path("user_id"), args.path("tenant_id"),
        args.path("access_request_id"), args.body<AccessRequestReviewDeny>());
  });
  calls.add("accessRequests.cancel", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().cancel(args.path("elements_config_id"),
                                                    args.path("user_id"), args.path("tenant_id"),
                                                    args.path("access_request_id"));
  });
  calls.add("accessRequests.updateReviewer", [](const Handle& handle, Arguments& args) {
    return handle.client().access_requests().update_reviewer(
        args.path("elements_config_id"), args.path("user_id"), args.path("tenant_id"),
        args.path("access_request_id"), args.body<AccessRequestReview>());
  });
}

}  // namespace permit::test
