#ifndef PERMIT_SERVICES_AUDIT_LOGS_H
#define PERMIT_SERVICES_AUDIT_LOGS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/models.h>
#include <permit/page.h>
#include <permit/timestamp.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of AuditLogsService::list and AuditLogsService::all. A filter that is
/// not set, which is `std::nullopt`, does not filter.
struct AuditLogListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of audit logs on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only decisions about some users, each one by the key, the email or the name, in full. An
  /// empty list throws. `std::nullopt` and `{}` do not filter.
  ///
  /// The API searches for each value in the key, the email and the name of a user, so it can also
  /// find other users: `ann@acme.com` finds `joann@acme.com`, and `123` finds `5123`. Compare
  /// AuditLogRead::user_key of each audit log if you need exactly these users. For a value of fewer
  /// than 3 characters, the API can return an empty list although there are decisions.
  std::optional<std::vector<std::string>> users{};
  /// Lists only decisions about one action, by its key.
  ///
  /// Use this only for a key without capital letters and hyphens. For another key, such as
  /// `createUser` or `read-all`, the API can return an empty list although there are decisions.
  /// List those without this filter, and compare AuditLogRead::action of each audit log. Compare it
  /// also if you need exactly one action: `read` can find `Read` and `read-all` too.
  std::optional<std::string> action{};
  /// Lists only decisions about some types of resources, by the key of each type, such as
  /// `document`. The API cannot list the decisions about one resource instance. An empty list
  /// throws. `std::nullopt` and `{}` do not filter.
  std::optional<std::vector<std::string>> resources{};
  /// Lists only decisions in one tenant, by its key.
  std::optional<std::string> tenant{};
  /// Lists only decisions with one result: true for allowed, and false for denied.
  std::optional<bool> decision{};
  /// Lists only decisions from this time on. It needs `to` too, because the API ignores one time
  /// without the other. The API takes whole seconds, so a time within a second is moved back to its
  /// start.
  std::optional<Timestamp> from{};
  /// Lists only decisions up to this time. It needs `from` too. A time within a second is moved on
  /// to its end.
  std::optional<Timestamp> to{};
  /// Lists only the decisions of one PDP, by the ID of the PDP configuration.
  std::optional<std::string> pdp_id{};
  /// Lists only the answers to one kind of query. If it is not set, the API takes
  /// AuditLogQueryType::check, which includes bulk checks. AuditLogQueryType::none is for every
  /// kind.
  std::optional<AuditLogQueryType> query_type{};
};

/// The audit logs of an environment, which record the decisions of its PDPs. A decision appears
/// here some time after the PDP made it.
///
/// An audit log holds what the application sent to the PDP, such as the attributes of a user. Its
/// text form leaves these values out, and still shows keys.
class AuditLogsService {
 public:
  /// Returns one page of the audit logs, with the newest first.
  ///
  /// The API gives only the first 10,000 audit logs of a list. It answers a page that would end
  /// after them with status 400, also if the page starts before. Use the filters to read others,
  /// such as `from` and `to`.
  ///
  /// Throws std::invalid_argument if only one of `from` and `to` is set, or if `to` is before
  /// `from`.
  [[nodiscard]] Page<AuditLogRead> list(const AuditLogListOptions& options = {}) const;
  /// Returns all audit logs that match, from the page of the options on, with the newest first.
  /// Only a loop over them sends requests.
  ///
  /// With the default page size, this reads up to 9,900 audit logs to the end. If there are more,
  /// it reads on until list() cannot reach the next page, and then throws an ApiError with status
  /// 400. That can be after the last audit log, because only an empty page ends the list. With a
  /// page size that does not divide 10,000, the last audit logs before the limit can be missing.
  /// Use `from` and `to` to read a shorter time.
  ///
  /// Throws std::invalid_argument as list() does, before the loop.
  [[nodiscard]] Paged<AuditLogRead> all(const AuditLogListOptions& options = {}) const;

  /// Returns an audit log by its ID, with the decision log of the policy engine.
  ///
  /// For a short time, there can be no such audit log here although list() has returned it. Then
  /// try again.
  ///
  /// Throws NotFoundError if there is no such audit log. Throws std::invalid_argument, and sends
  /// nothing, for a text that cannot be an ID, such as a blank text or one with a slash.
  [[nodiscard]] AuditLogDetailedRead get(std::string_view audit_log_id) const;

 private:
  friend class Client;
  explicit AuditLogsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_AUDIT_LOGS_H
