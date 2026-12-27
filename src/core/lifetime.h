#ifndef PERMIT_CORE_LIFETIME_H
#define PERMIT_CORE_LIFETIME_H

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>

#include "core/deadline.h"

namespace permit::detail {

/// Whether a client is closed. Every wait of the SDK ends when it closes.
class Lifetime {
 public:
  Lifetime() : signal_(std::make_shared<Signal>()) {}
  /// Makes the lifetime of a view: it is closed when it or the first client is closed. The view of
  /// a view gets the first client too, so closing one view never closes another.
  explicit Lifetime(const std::shared_ptr<const Lifetime>& first)
      : first_(first->first_ ? first->first_ : first), signal_(first_->signal_) {}

  [[nodiscard]] bool closed() const noexcept {
    return closed_ || (first_ != nullptr && first_->closed_);
  }
  void close() noexcept;
  /// Waits until `end`, or until `ready` returns true. Ends at once if the lifetime closes, so ask
  /// closed() after it. `ready` runs under the mutex of the signal.
  void wait_until(Deadline::Clock::time_point end, const std::function<bool()>& ready = {}) const;
  /// Makes every wait of the client call its `ready` again. Takes the mutex of the signal first, so
  /// a change that was made before this call is never missed.
  void notify() const;

 private:
  struct Signal {
    std::mutex mutex;
    std::condition_variable changed;
  };
  std::atomic<bool> closed_{false};
  std::shared_ptr<const Lifetime> first_{};
  std::shared_ptr<Signal> signal_;
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_LIFETIME_H
