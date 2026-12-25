#ifndef PERMIT_CORE_DEADLINE_H
#define PERMIT_CORE_DEADLINE_H

#include <algorithm>
#include <chrono>

namespace permit::detail {

/// The end of a whole call: scope lookup, attempts, waits, bodies, and the pages of a search.
class Deadline {
 public:
  using Clock = std::chrono::steady_clock;

  explicit Deadline(std::chrono::milliseconds limit)
      : limit_(std::min(limit, longest)), end_(Clock::now() + limit_) {}

  [[nodiscard]] Clock::time_point end() const noexcept { return end_; }
  [[nodiscard]] std::chrono::milliseconds limit() const noexcept { return limit_; }
  /// The time that is left, rounded up, and never negative.
  [[nodiscard]] std::chrono::milliseconds left() const {
    return std::max(std::chrono::ceil<std::chrono::milliseconds>(end_ - Clock::now()),
                    std::chrono::milliseconds::zero());
  }
  [[nodiscard]] bool passed() const { return Clock::now() >= end_; }

 private:
  /// One year for the caller and one for the wait of the server. The clock can hold it.
  static constexpr std::chrono::milliseconds longest = std::chrono::hours(2 * 365 * 24);

  std::chrono::milliseconds limit_;
  Clock::time_point end_;
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_DEADLINE_H
