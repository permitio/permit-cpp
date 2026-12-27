#include "client/scope_source.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/transport.h"

namespace permit::test {
namespace {

using detail::CallFailed;
using detail::Deadline;
using detail::Lifetime;
using detail::NoReply;
using detail::ScopeSource;
using testing::Each;
using testing::Optional;
using testing::UnorderedElementsAre;
using namespace std::chrono_literals;

/// Returns the project, or the text of the error.
std::string project_of(ScopeSource& source, const Deadline& deadline, const Lifetime& lifetime,
                       const ScopeSource::Lookup& look_up) {
  try {
    return source.get(deadline, lifetime, look_up).project.value_or("none");
  } catch (const NoReply& error) {
    return error.cause() == NoReply::Cause::closed ? "closed" : "timeout";
  } catch (const std::runtime_error& error) {
    return error.what();
  }
}

/// One thread that looks the scope up, and others that wait for it.
struct ScopeSourceTest : testing::Test {
  /// Returns an error of a lookup, which lives until all threads have ended. The thread sanitizer
  /// does not see how the C++ library counts the users of an error, so it would take the end of an
  /// error in one thread for a race with a thread that read it.
  std::exception_ptr error_with(const std::string& text) {
    return errors.emplace_back(std::make_exception_ptr(std::runtime_error(text)));
  }

  /// Starts the thread that sends, and returns when its lookup runs. The lookup ends with `end`
  /// after release().
  void start_lookup(const ScopeSource::Lookup& end) {
    threads.emplace_back([this, end] {
      sender = project_of(source, Deadline(60s), *first, [this, &end] {
        ++lookups;
        lifetime_wait(released);
        return end();
      });
    });
    while (lookups == 0) std::this_thread::sleep_for(1ms);
  }

  /// Starts a thread that needs the same scope. Its own lookup, if there is one, gives `again`.
  void start_waiter(std::chrono::milliseconds limit, std::shared_ptr<const Lifetime> lifetime) {
    const std::size_t index = started++;
    threads.emplace_back([this, index, limit, lifetime = std::move(lifetime)] {
      const Deadline deadline(limit);
      ++entered;
      waiters.at(index) = project_of(source, deadline, *lifetime, [this] {
        ++lookups;
        return Scope("again");
      });
    });
  }

  /// Returns when a waiter has ended, although the lookup still runs.
  void join_waiter(std::size_t index) { threads.at(index + 1).join(); }

  void release() {
    // Nothing shows that a thread waits, so give each one the time for it.
    while (entered < started) std::this_thread::sleep_for(1ms);
    std::this_thread::sleep_for(100ms);
    released = true;
    join();
  }

  void join() {
    released = true;
    for (std::thread& thread : threads) {
      if (thread.joinable()) thread.join();
    }
    threads.clear();
  }

  static void lifetime_wait(const std::atomic<bool>& ended) {
    while (!ended) std::this_thread::sleep_for(1ms);
  }

  const std::shared_ptr<Lifetime> first = std::make_shared<Lifetime>();
  ScopeSource source{};
  std::atomic<int> lookups{0};
  std::string sender{};
  std::vector<std::string> waiters = std::vector<std::string>(8);

  std::atomic<bool> released{false};
  std::atomic<std::size_t> entered{0};
  std::size_t started = 0;
  std::vector<std::exception_ptr> errors{};
  std::vector<std::thread> threads{};

 protected:
  void TearDown() override { join(); }
};

TEST_F(ScopeSourceTest, AGivenScopeNeedsNoLookup) {
  ScopeSource given(Scope("p", "e"));
  const Scope scope = given.get(Deadline(1s), *first, [this] {
    ++lookups;
    return Scope("other");
  });
  EXPECT_THAT(scope.project, Optional(std::string("p")));
  EXPECT_THAT(scope.environment, Optional(std::string("e")));
  EXPECT_EQ(lookups, 0);
}

TEST_F(ScopeSourceTest, KeepsTheFirstAnswer) {
  const auto look_up = [this] { return Scope("p" + std::to_string(++lookups)); };
  EXPECT_EQ(project_of(source, Deadline(1s), *first, look_up), "p1");
  EXPECT_EQ(project_of(source, Deadline(1s), *first, look_up), "p1");
}

TEST_F(ScopeSourceTest, KeepsNoFailure) {
  EXPECT_EQ(project_of(source, Deadline(1s), *first,
                       [this] { return CallFailed{error_with("status 401")}; }),
            "status 401");
  EXPECT_EQ(project_of(source, Deadline(1s), *first, [] { return Scope("p"); }), "p");
}

TEST_F(ScopeSourceTest, ManyThreadsShareOneLookup) {
  start_lookup([] { return Scope("p"); });
  for (std::size_t i = 0; i < waiters.size(); ++i) start_waiter(60s, first);
  release();
  EXPECT_EQ(sender, "p");
  EXPECT_THAT(waiters, Each(std::string("p")));
  EXPECT_EQ(lookups, 1);
}

TEST_F(ScopeSourceTest, EveryWaiterGetsTheErrorOfTheServer) {
  start_lookup([this] { return CallFailed{error_with("status 401")}; });
  for (std::size_t i = 0; i < waiters.size(); ++i) start_waiter(60s, first);
  release();
  EXPECT_EQ(sender, "status 401");
  EXPECT_THAT(waiters, Each(std::string("status 401")));
  EXPECT_EQ(lookups, 1);
}

TEST_F(ScopeSourceTest, OneWaiterAsksAgainAfterACallerThatGaveUp) {
  start_lookup([this] { return CallFailed{error_with("its own time limit"), true}; });
  for (std::size_t i = 0; i < waiters.size(); ++i) start_waiter(60s, first);
  release();
  EXPECT_EQ(sender, "its own time limit");
  EXPECT_THAT(waiters, Each(std::string("again")));
  EXPECT_EQ(lookups, 2);
}

TEST_F(ScopeSourceTest, OnlyAWaiterWithTimeForAnotherAttemptAsksAgain) {
  start_lookup([this] { return CallFailed{error_with("status 503"), false, 30s}; });
  waiters.resize(2);
  start_waiter(20s, first);
  start_waiter(60s, first);
  release();
  EXPECT_EQ(sender, "status 503");
  EXPECT_THAT(waiters, testing::ElementsAre("status 503", "again"));
  EXPECT_EQ(lookups, 2);
}

TEST_F(ScopeSourceTest, AWaiterAsksAgainAfterAnyOtherException) {
  start_lookup([this]() -> Scope { std::rethrow_exception(error_with("no memory")); });
  waiters.resize(1);
  start_waiter(60s, first);
  release();
  EXPECT_EQ(sender, "no memory");
  EXPECT_THAT(waiters, testing::ElementsAre("again"));
}

TEST_F(ScopeSourceTest, AWaiterEndsAtItsOwnTimeLimit) {
  start_lookup([] { return Scope("p"); });
  waiters.resize(1);
  start_waiter(50ms, first);
  join_waiter(0);
  release();
  EXPECT_EQ(sender, "p");
  EXPECT_THAT(waiters, testing::ElementsAre("timeout"));
  EXPECT_EQ(lookups, 1);
}

TEST_F(ScopeSourceTest, AWaiterEndsWithItsOwnView) {
  const auto view = std::make_shared<Lifetime>(first);
  start_lookup([] { return Scope("p"); });
  waiters.resize(2);
  start_waiter(60s, view);
  start_waiter(60s, first);
  view->close();
  join_waiter(0);
  release();
  EXPECT_EQ(sender, "p");
  EXPECT_THAT(waiters, UnorderedElementsAre("closed", "p"));
  EXPECT_EQ(lookups, 1);
}

TEST_F(ScopeSourceTest, NoTimeLeftMeansNoLookup) {
  EXPECT_EQ(project_of(source, Deadline(0ms), *first,
                       [this] {
                         ++lookups;
                         return Scope("p");
                       }),
            "timeout");
  EXPECT_EQ(lookups, 0);
}

}  // namespace
}  // namespace permit::test
