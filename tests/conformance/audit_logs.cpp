#include <permit/services/audit_logs.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

AuditLogListOptions list_options(Arguments& args) {
  AuditLogListOptions options;
  args.paging(options);
  args.query("action", options.action);
  args.query("decision", options.decision);
  args.query("pdp_id", options.pdp_id);
  args.query("query", options.query_type);
  args.query("resources", options.resources);
  args.query("tenant", options.tenant);
  args.query("timestamp_from", options.from);
  args.query("timestamp_to", options.to);
  args.query("users", options.users);
  return options;
}

}  // namespace

void add_audit_logs(Calls& calls) {
  calls.add_list(
      "auditLogs.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().audit_logs().list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().audit_logs().all(list_options(args));
      });
  calls.add("auditLogs.get", [](const Handle& handle, Arguments& args) {
    return handle.client().audit_logs().get(args.path("log_id"));
  });
}

}  // namespace permit::test
