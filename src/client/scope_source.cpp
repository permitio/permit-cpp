#include "client/scope_source.h"

#include "core/transport.h"

namespace permit::detail {
namespace {

/// Returns whether a failure is the result for a caller with this much time left. If not, the
/// caller asks again.
bool is_for(const CallFailed& failure, std::chrono::milliseconds left) {
  if (failure.only_this_caller) return false;
  return !failure.next_attempt_in || *failure.next_attempt_in >= left;
}

}  // namespace

Scope ScopeSource::get(const Deadline& deadline, const Lifetime& lifetime, const Lookup& look_up) {
  while (true) {
    std::shared_ptr<Round> round;
    bool is_first = false;
    {
      const std::scoped_lock hold(mutex_);
      if (known_) return *known_;
      if (lifetime.closed()) throw NoReply(NoReply::Cause::closed, "the client was closed");
      if (deadline.passed()) throw NoReply(NoReply::Cause::timeout, "the time limit ended");
      is_first = running_ == nullptr;
      if (is_first) running_ = std::make_shared<Round>();
      round = running_;
    }
    if (is_first) return run(*round, lifetime, look_up);

    lifetime.wait_until(deadline.end(), [&round] { return round->ended.load(); });
    if (round->ended && round->failure && is_for(*round->failure, deadline.left())) {
      std::rethrow_exception(round->failure->error);
    }
  }
}

Scope ScopeSource::run(Round& round, const Lifetime& lifetime, const Lookup& look_up) {
  CallFailed failure;
  try {
    std::variant<Scope, CallFailed> end = look_up();
    if (auto* const scope = std::get_if<Scope>(&end)) {
      finish(round, lifetime, *scope, std::nullopt);
      return std::move(*scope);
    }
    failure = std::get<CallFailed>(std::move(end));
  } catch (...) {
    // Such as a lack of memory, which says nothing about the server.
    failure = CallFailed{std::current_exception(), true};
  }
  finish(round, lifetime, std::nullopt, failure);
  std::rethrow_exception(failure.error);
}

void ScopeSource::finish(Round& round, const Lifetime& lifetime, std::optional<Scope> scope,
                         std::optional<CallFailed> failure) {
  {
    const std::scoped_lock hold(mutex_);
    known_ = std::move(scope);
    running_ = nullptr;
  }
  round.failure = std::move(failure);
  round.ended = true;
  lifetime.notify();
}

}  // namespace permit::detail
