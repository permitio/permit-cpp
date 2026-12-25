#ifndef PERMIT_TESTS_SUPPORT_FAKE_TRANSPORT_H
#define PERMIT_TESTS_SUPPORT_FAKE_TRANSPORT_H

#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "core/transport.h"

namespace permit::test {

/// A transport without a network. Each request takes the next step of the plan, and a request
/// without a step fails the test. Any thread may call it.
class FakeTransport final : public detail::Transport {
 public:
  using Step = std::function<detail::HttpReply(const detail::HttpRequest&)>;

  /// A request, and the time that was left for it.
  struct Sent {
    detail::HttpRequest request;
    std::chrono::milliseconds left{0};
  };

  FakeTransport& then(detail::HttpReply reply) {
    return then_do([reply = std::move(reply)](const detail::HttpRequest&) { return reply; });
  }
  FakeTransport& then_throw(const detail::NoReply& error) {
    return then_do([error](const detail::HttpRequest&) -> detail::HttpReply { throw error; });
  }
  /// Runs `step`, which returns the reply or throws, such as after it closed the client.
  FakeTransport& then_do(Step step) {
    const std::scoped_lock hold(mutex_);
    steps_.push_back(std::move(step));
    return *this;
  }

  [[nodiscard]] detail::HttpReply send(const detail::HttpRequest& request,
                                       const detail::Deadline& deadline,
                                       const detail::Lifetime& lifetime) override {
    if (lifetime.closed()) throw detail::NoReply(detail::NoReply::Cause::closed, "closed");
    return take_step(request, deadline)(request);
  }
  void wake() noexcept override { ++wakes_; }
  void close_idle() noexcept override { ++closes_; }

  [[nodiscard]] std::vector<Sent> sent() const {
    const std::scoped_lock hold(mutex_);
    return sent_;
  }
  /// How often wake() ran.
  [[nodiscard]] int wakes() const noexcept { return wakes_; }
  /// How often close_idle() ran.
  [[nodiscard]] int closes() const noexcept { return closes_; }

 private:
  Step take_step(const detail::HttpRequest& request, const detail::Deadline& deadline) {
    const std::scoped_lock hold(mutex_);
    sent_.push_back({request, deadline.left()});
    if (steps_.empty()) {
      ADD_FAILURE() << "the fake transport has no step for " << request.method << " "
                    << request.url;
      throw detail::NoReply(detail::NoReply::Cause::not_sent, "the test has no step for this");
    }
    Step step = std::move(steps_.front());
    steps_.pop_front();
    return step;
  }

  mutable std::mutex mutex_{};
  std::deque<Step> steps_{};
  std::vector<Sent> sent_{};
  std::atomic<int> wakes_{0};
  std::atomic<int> closes_{0};
};

}  // namespace permit::test

#endif  // PERMIT_TESTS_SUPPORT_FAKE_TRANSPORT_H
