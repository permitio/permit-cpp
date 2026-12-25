#ifndef PERMIT_CLIENT_HTTP_CALLER_H
#define PERMIT_CLIENT_HTTP_CALLER_H

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include <permit/client_options.h>

#include "client/caller.h"
#include "client/scope_source.h"
#include "client/settings.h"
#include "core/endpoint.h"
#include "core/failures.h"
#include "core/lifetime.h"
#include "core/log.h"
#include "core/redactor.h"
#include "core/retries.h"
#include "core/transport.h"

namespace permit::detail {

/// What a client shares with all its views.
struct SharedParts {
  Settings settings;
  std::unique_ptr<Transport> api;
  std::unique_ptr<Transport> pdp;
  Retries retries;
  Log log;
};

/// What a client or a view has of its own.
struct View {
  std::shared_ptr<Lifetime> lifetime;
  std::shared_ptr<ScopeSource> scope;
  std::chrono::milliseconds api_timeout;
  std::chrono::milliseconds pdp_timeout;
  /// It comes from with_scope. The PDP acts only in the scope of its own key.
  bool is_in_other_scope = false;
  /// How long the PDP waits after a fact.
  std::optional<SyncWait> wait{};
  /// The wait comes from wait_for_sync of a service, so a fact that cannot wait is refused.
  bool must_wait = false;
};

/// The Caller of a client: it chooses the server, fills in the scope, sends again what may be sent
/// again, and turns every failure into a public error.
class HttpCaller final : public Caller {
 public:
  HttpCaller(std::shared_ptr<const SharedParts> shared, View view);

  void require_open() const override;
  [[nodiscard]] Deadline deadline(const Call& call) const override;
  [[nodiscard]] Reply send(const Call& call, const Deadline& deadline) const override;
  [[nodiscard]] Reply send_next(const Call& call, const Deadline& deadline) const override;
  [[nodiscard]] std::shared_ptr<const Caller> with_wait(const SyncWait& wait) const override;

  /// Returns the scope of the client. It asks the API if it is that of the API key, and nobody
  /// asked before.
  [[nodiscard]] Scope scope(const Deadline& deadline) const;

 private:
  /// How the attempts of a call ended.
  struct Outcome {
    std::variant<HttpReply, NoReply> last;
    /// An attempt before the last one may have done the work.
    bool unclear = false;
    /// Set if the time was too short for another attempt after this wait.
    std::optional<std::chrono::milliseconds> next_attempt_in{};
  };

  [[nodiscard]] bool goes_to_pdp(const Call& call) const;
  [[nodiscard]] const Endpoint& endpoint_of(const Call& call) const;
  /// Returns the wait of the PDP after this call, or null if there is none.
  [[nodiscard]] const SyncWait* wait_of(const Call& call) const;
  void refuse_what_the_pdp_cannot_do(const Call& call) const;

  [[nodiscard]] HttpRequest request_for(const Call& call, const Deadline& deadline) const;
  [[nodiscard]] Headers headers_for(const Call& call) const;

  [[nodiscard]] Outcome attempts(const Call& call, const HttpRequest& request,
                                 const Deadline& deadline) const;
  [[nodiscard]] std::variant<HttpReply, NoReply> attempt(const Call& call, int number,
                                                         const HttpRequest& request,
                                                         const Deadline& deadline) const;
  /// Returns the reply if the call succeeded, else throws the public error.
  [[nodiscard]] Reply result_of(const Call& call, const Deadline& deadline, Outcome outcome) const;
  [[nodiscard]] std::variant<Scope, CallFailed> look_up_scope(const Call& call,
                                                              const Deadline& deadline) const;

  [[nodiscard]] Redactor redactor_for(const Call& call) const;
  [[nodiscard]] Failures failures_of(const Call& call, const Redactor& redactor) const;
  [[noreturn]] void throw_no_reply(const Call& call, const NoReply& error,
                                   const Deadline& deadline) const;
  [[nodiscard]] UnexpectedResponseError unexpected(const Call& call, const Reply& reply,
                                                   std::string_view problem) const override;

  std::shared_ptr<const SharedParts> shared_;
  View view_;
};

}  // namespace permit::detail

#endif  // PERMIT_CLIENT_HTTP_CALLER_H
