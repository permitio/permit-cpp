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

// The API ignores both times if one of them is missing or 0. These stand for one that is not set.
constexpr std::int64_t first_time = 1;
constexpr std::int64_t last_time = 253402300799;  // 9999-12-31T23:59:59Z

/// Returns the seconds since 1970.
std::int64_t to_send(std::chrono::time_point<std::chrono::system_clock, seconds> time) {
  return std::max<std::int64_t>(time.time_since_epoch().count(), first_time);
}

/// Adds both times or none.
void add_times(Query& query, const AuditLogListOptions& options) {
  if (!options.from && !options.to) return;
  if (options.from && options.to && *options.to < *options.from) {
    throw std::invalid_argument("list_audit_logs: to is before from");
  }
  const std::int64_t from =
      options.from ? to_send(std::chrono::floor<seconds>(*options.from)) : first_time;
  const std::int64_t to = options.to ? to_send(std::chrono::ceil<seconds>(*options.to)) : last_time;
  query.add_number("timestamp_from", from).add_number("timestamp_to", to);
}

Call list_call(const AuditLogListOptions& options) {
  Call call = Call::in_scope(routes::list_audit_logs);
  call.query.add_key("action", options.action);
  if (options.decision) call.query.add("decision", *options.decision ? "true" : "false");
  call.query.add_key("pdp_id", options.pdp_id);
  if (options.query_type) call.query.add_key("query", options.query_type->value());
  call.query.add_keys("resources", options.resources).add_key("tenant", options.tenant);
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
