#ifndef PERMIT_CORE_RETRIES_H
#define PERMIT_CORE_RETRIES_H

#include <chrono>
#include <functional>
#include <optional>
#include <string_view>

#include <permit/client_options.h>

#include "core/call.h"
#include "core/route.h"
#include "core/transport.h"

namespace permit::detail {

/// Decides whether a request is sent again, and after which wait.
class Retries {
 public:
  /// `random` gives a value in [0, 1).
  Retries(RetryPolicy policy, std::function<double()> random);

  struct Failure {
    int status = 0;  // 0 if there was no reply
    bool may_have_arrived = false;
    std::optional<std::chrono::milliseconds> retry_after{};
  };
  /// Returns the wait before the next attempt, or nothing if this failure is the result. `attempt`
  /// is the number of the attempt that failed, from 1. `unclear` says that an earlier attempt may
  /// have done the work.
  ///
  /// A wait that is not shorter than the time that is left is for the Caller: the failure is then
  /// the result, at once.
  [[nodiscard]] std::optional<std::chrono::milliseconds> next(Resend resend, int attempt,
                                                              const Failure& failure,
                                                              bool unclear) const;

 private:
  [[nodiscard]] std::chrono::milliseconds backoff(int attempt) const;

  RetryPolicy policy_;
  std::function<double()> random_;
};

/// Returns how an attempt without a reply counts, or nothing if the call ends with it: at the time
/// limit, after close(), without the password of a proxy, and after a reply that is too large.
std::optional<Retries::Failure> failure_of(NoReply::Cause cause);

/// Returns whether the server may have done the work, although the attempt failed.
bool is_unclear(const Retries::Failure& failure);

/// Reads the header Retry-After: seconds, or an HTTP date, where a past one is 0. Returns nothing
/// for anything else.
std::optional<std::chrono::milliseconds> parse_retry_after(
    std::string_view text, std::chrono::system_clock::time_point now);

/// Returns whether the reply to a repeated DELETE says that the object is not there any more, so
/// that an earlier attempt deleted it. `unclear` as for Retries::next.
bool is_deleted_before(const Call& call, const HttpReply& reply, bool unclear);

}  // namespace permit::detail

#endif  // PERMIT_CORE_RETRIES_H
