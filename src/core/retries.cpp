#include "core/retries.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include <permit/timestamp.h>

#include "core/error_body.h"
#include "json/codec.h"
#include "json/number.h"

namespace permit::detail {
namespace {

using std::chrono::milliseconds;
using std::chrono::seconds;

constexpr int too_many_requests = 429;
constexpr int conflict = 409;

/// The server did not do the work, or a second request can find out.
bool is_passing(int status) noexcept {
  return status == too_many_requests || status == 500 || status == 502 || status == 503 ||
         status == 504;
}

bool may_send_again(Resend resend, const Retries::Failure& failure, bool unclear) noexcept {
  switch (resend) {
    case Resend::never:
      return false;
    case Resend::if_refused:
      return failure.status == too_many_requests;
    case Resend::if_failed:
      return failure.status == 0 || is_passing(failure.status) ||
             (failure.status == conflict && unclear);
    case Resend::if_failed_or_conflict:
      return failure.status == 0 || is_passing(failure.status) || failure.status == conflict;
  }
  return false;
}

/// Reads a date such as `Wed, 23 Dec 2026 10:00:00 GMT`.
std::optional<Timestamp> parse_http_date(std::string_view text) {
  constexpr std::string_view form = "Wed, 23 Dec 2026 10:00:00 GMT";
  constexpr std::array<std::string_view, 7> days{"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  constexpr std::array<std::string_view, 12> months{"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (text.size() != form.size() || text.substr(3, 2) != ", " || text[7] != ' ' ||
      text[11] != ' ' || text[16] != ' ' || text.substr(25) != " GMT" ||
      std::find(days.begin(), days.end(), text.substr(0, 3)) == days.end()) {
    return std::nullopt;
  }
  std::size_t month = 0;
  while (month < months.size() && months.at(month) != text.substr(8, 3)) ++month;
  if (month == months.size()) return std::nullopt;

  const std::string number = std::to_string(month + 1);
  std::string time(text.substr(12, 4));
  time.append(number.size() == 1 ? "-0" : "-").append(number).append("-");
  time.append(text.substr(5, 2)).append("T").append(text.substr(17, 8)).append("Z");
  try {
    return Codec<Timestamp>::read(time, Where{"Retry-After", ""});
  } catch (const InvalidReply&) {
    return std::nullopt;
  }
}

}  // namespace

Retries::Retries(RetryPolicy policy, std::function<double()> random)
    : policy_(policy), random_(std::move(random)) {}

std::optional<milliseconds> Retries::next(Resend resend, int attempt, const Failure& failure,
                                          bool unclear) const {
  constexpr milliseconds longest = seconds(60);
  if (attempt > policy_.max_retries || !may_send_again(resend, failure, unclear)) {
    return std::nullopt;
  }
  if (!failure.retry_after) return backoff(attempt);
  if (*failure.retry_after > longest) return std::nullopt;
  return failure.retry_after;
}

milliseconds Retries::backoff(int attempt) const {
  constexpr unsigned most_doublings = 20;
  const unsigned doublings = std::min(static_cast<unsigned>(attempt) - 1, most_doublings);
  const milliseconds most = std::min(milliseconds(200U << doublings), policy_.max_backoff);
  return milliseconds(static_cast<std::int64_t>(random_() * static_cast<double>(most.count() + 1)));
}

std::optional<Retries::Failure> failure_of(NoReply::Cause cause) {
  switch (cause) {
    case NoReply::Cause::not_sent:
      return Retries::Failure{};
    case NoReply::Cause::lost:
      return Retries::Failure{0, true};
    case NoReply::Cause::proxy_password:
    case NoReply::Cause::timeout:
    case NoReply::Cause::closed:
    case NoReply::Cause::too_large:
      break;
  }
  return std::nullopt;
}

bool is_unclear(const Retries::Failure& failure) {
  return failure.may_have_arrived || failure.status >= 500;
}

std::optional<milliseconds> parse_retry_after(std::string_view text,
                                              std::chrono::system_clock::time_point now) {
  if (!text.empty() && text.find_first_not_of("0123456789") == std::string_view::npos) {
    const std::optional<std::int64_t> number = to_integer<std::int64_t>(text);
    if (!number) return std::nullopt;
    constexpr auto most = std::chrono::duration_cast<seconds>(milliseconds::max());
    return std::min(seconds(*number), most);
  }
  const std::optional<Timestamp> date = parse_http_date(text);
  if (!date) return std::nullopt;
  // A clock that counts nanoseconds cannot hold each date.
  const auto start = std::chrono::floor<Timestamp::duration>(now);
  return std::max(std::chrono::ceil<milliseconds>(*date - start), milliseconds::zero());
}

bool is_deleted_before(const Call& call, const HttpReply& reply, bool unclear) {
  if (!unclear || reply.status != 404 || call.route.method != "DELETE" || call.body) return false;
  const ErrorBody error = read_error_body(reply.body);
  if (error.code) return *error.code == "NOT_FOUND";
  constexpr std::string_view no_user = "No such user found under tenant ";
  return error.message && std::string_view(*error.message).substr(0, no_user.size()) == no_user;
}

}  // namespace permit::detail
