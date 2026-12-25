#include "core/lifetime.h"

#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

namespace permit::test {
namespace {

using detail::Deadline;
using detail::Lifetime;
using namespace std::chrono_literals;

/// Far more than a wait of these tests takes.
Deadline::Clock::time_point much_later() { return Deadline::Clock::now() + 30s; }

TEST(LifetimeTest, IsOpenUntilItCloses) {
  Lifetime lifetime;
  EXPECT_FALSE(lifetime.closed());
  lifetime.close();
  EXPECT_TRUE(lifetime.closed());
}

TEST(LifetimeTest, AViewClosesWithTheFirstClient) {
  const auto first = std::make_shared<Lifetime>();
  const auto view = std::make_shared<Lifetime>(first);
  const Lifetime view_of_view(view);
  first->close();
  EXPECT_TRUE(view->closed());
  EXPECT_TRUE(view_of_view.closed());
}

TEST(LifetimeTest, AViewClosesNothingElse) {
  const auto first = std::make_shared<Lifetime>();
  const auto view = std::make_shared<Lifetime>(first);
  const Lifetime view_of_view(view);
  view->close();
  EXPECT_TRUE(view->closed());
  EXPECT_FALSE(first->closed());
  EXPECT_FALSE(view_of_view.closed());
}

TEST(LifetimeTest, AWaitLastsUntilItsEnd) {
  const Lifetime lifetime;
  const auto start = Deadline::Clock::now();
  lifetime.wait_until(start + 20ms);
  EXPECT_GE(Deadline::Clock::now() - start, 20ms);
}

TEST(LifetimeTest, AWaitEndsWhenItIsReady) {
  const Lifetime lifetime;
  lifetime.wait_until(much_later(), [] { return true; });

  std::atomic<bool> ready{false};
  std::thread other([&] {
    std::this_thread::sleep_for(20ms);
    ready = true;
    lifetime.notify();
  });
  const auto start = Deadline::Clock::now();
  lifetime.wait_until(much_later(), [&] { return ready.load(); });
  EXPECT_LT(Deadline::Clock::now() - start, 5s);
  other.join();
}

TEST(LifetimeTest, CloseEndsTheWaitOfAView) {
  const auto first = std::make_shared<Lifetime>();
  const Lifetime view(first);
  std::thread other([&] {
    std::this_thread::sleep_for(20ms);
    first->close();
  });
  const auto start = Deadline::Clock::now();
  view.wait_until(much_later());
  EXPECT_LT(Deadline::Clock::now() - start, 5s);
  EXPECT_TRUE(view.closed());
  other.join();
}

TEST(LifetimeTest, AWaitAfterCloseEndsAtOnce) {
  Lifetime lifetime;
  lifetime.close();
  const auto start = Deadline::Clock::now();
  lifetime.wait_until(much_later(), [] { return false; });
  EXPECT_LT(Deadline::Clock::now() - start, 5s);
}

}  // namespace
}  // namespace permit::test
