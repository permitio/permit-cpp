#ifndef PERMIT_CLIENT_SCOPE_SOURCE_H
#define PERMIT_CLIENT_SCOPE_SOURCE_H

#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <variant>

#include <permit/client_options.h>

#include "core/deadline.h"
#include "core/lifetime.h"

namespace permit::detail {

/// How a lookup of the scope ends without a result.
struct CallFailed {
  /// What get() throws, in each thread that gets this failure.
  std::exception_ptr error;
  /// The time limit or close() of this caller ended the lookup, which says nothing about the
  /// server.
  bool only_this_caller = false;
  /// Set if there would have been another attempt after this wait, but not enough time for it.
  std::optional<std::chrono::milliseconds> next_attempt_in{};
};

/// The scope of a client and its views: a given one, or that of the API key.
///
/// The first thread that needs the scope of the key looks it up, and the others wait for it. A
/// failure is not kept.
class ScopeSource {
 public:
  /// Asks the API, with the time limit and the lifetime of the caller.
  using Lookup = std::function<std::variant<Scope, CallFailed>()>;

  /// The scope of the API key.
  ScopeSource() = default;
  explicit ScopeSource(Scope given) : known_(std::move(given)) {}

  /// Returns the scope, and calls `look_up` if this is the thread that has to ask. All lifetimes
  /// must belong to one client.
  ///
  /// Throws the error of the lookup, also of one in another thread. Throws NoReply if the time
  /// limit or close() ends the wait for another thread.
  [[nodiscard]] Scope get(const Deadline& deadline, const Lifetime& lifetime,
                          const Lookup& look_up);

 private:
  /// One lookup. `failure` does not change after `ended` is true.
  struct Round {
    std::atomic<bool> ended{false};
    std::optional<CallFailed> failure{};
  };

  [[nodiscard]] Scope run(Round& round, const Lifetime& lifetime, const Lookup& look_up);
  void finish(Round& round, const Lifetime& lifetime, std::optional<Scope> scope,
              std::optional<CallFailed> failure);

  std::mutex mutex_{};
  std::optional<Scope> known_{};
  std::shared_ptr<Round> running_{};
};

}  // namespace permit::detail

#endif  // PERMIT_CLIENT_SCOPE_SOURCE_H
