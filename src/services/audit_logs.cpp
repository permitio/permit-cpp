#include <permit/services/audit_logs.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdexcept>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Query;
using std::chrono::seconds;
namespace routes = detail::routes;

/// Returns the seconds since 1970, but at least 1: the API ignores both times if one of them is 0.
std::int64_t to_send(std::chrono::time_point<std::chrono::system_clock, seconds> time) {
  return std::max<std::int64_t>(time.time_since_epoch().count(), 1);
}

/// Adds both times or none.
void add_times(Query& query, const AuditLogListOptions& options) {
  if (!options.from && !options.to) return;
  if (!options.from || !options.to) {
    throw std::invalid_argument(
        "list_audit_logs: only one of from and to is set. Set both, because the API ignores one "
        "alone");
  }
  if (*options.to < *options.from) {
    throw std::invalid_argument("list_audit_logs: to is before from");
  }
  query.add_number("timestamp_from", to_send(std::chrono::floor<seconds>(*options.from)))
      .add_number("timestamp_to", to_send(std::chrono::ceil<seconds>(*options.to)));
}

Call list_call(const AuditLogListOptions& options) {
  Call call = Call::in_scope(routes::list_audit_logs);
  call.query.add("action", options.action);
  if (options.decision) call.query.add("decision", *options.decision ? "true" : "false");
  call.query.add("pdp_id", options.pdp_id);
  if (options.query_type) call.query.add("query", options.query_type->value());
  call.query.add_keys("resources", options.resources).add("tenant", options.tenant);
  add_times(call.query, options);
  call.query.add_keys("users", options.users);
  return call;
}

}  // namespace

Page<AuditLogRead> AuditLogsService::list(const AuditLogListOptions& options) const {
  api_->require_open();
  return api_->list<AuditLogRead>(list_call(options), detail::paging(options));
}

Paged<AuditLogRead> AuditLogsService::all(const AuditLogListOptions& options) const {
  api_->require_open();
  return api_->all<AuditLogRead>(list_call(options), detail::paging(options));
}

AuditLogDetailedRead AuditLogsService::get(std::string_view audit_log_id) const {
  return api_->read<AuditLogDetailedRead>(
      Call::in_scope(routes::get_detailed_audit_log, {audit_log_id}));
}

}  // namespace permit
