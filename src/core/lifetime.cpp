#include "core/lifetime.h"

namespace permit::detail {

void Lifetime::close() noexcept {
  closed_ = true;
  notify();
}

void Lifetime::wait_until(Deadline::Clock::time_point end,
                          const std::function<bool()>& ready) const {
  std::unique_lock<std::mutex> hold(signal_->mutex);
  signal_->changed.wait_until(hold, end, [&] { return closed() || (ready && ready()); });
}

void Lifetime::notify() const {
  const std::scoped_lock hold(signal_->mutex);
  signal_->changed.notify_all();
}

}  // namespace permit::detail
