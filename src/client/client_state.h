#ifndef PERMIT_CLIENT_CLIENT_STATE_H
#define PERMIT_CLIENT_CLIENT_STATE_H

#include <chrono>
#include <functional>
#include <memory>

#include <permit/client_options.h>

#include "client/http_caller.h"
#include "client/settings.h"
#include "core/transport.h"

namespace permit::detail {

/// A client, or a view of one. All copies of a public Client hold the same one.
class ClientState {
 public:
  /// Makes the first client. `random` gives a value in [0, 1), and any thread may call it.
  ClientState(Settings settings, std::unique_ptr<Transport> api, std::unique_ptr<Transport> pdp,
              std::function<double()> random);
  /// Makes a view, which has its own lifetime.
  ClientState(std::shared_ptr<const SharedParts> shared, View view);
  ClientState(const ClientState&) = delete;
  ClientState& operator=(const ClientState&) = delete;
  ~ClientState() = default;

  /// Sends the calls of this client. It can live longer than the client.
  [[nodiscard]] std::shared_ptr<const Caller> caller() const noexcept { return caller_; }
  /// The settings of the first client. The time limits and the scope of a view are its own.
  [[nodiscard]] const Settings& settings() const noexcept { return shared_->settings; }
  [[nodiscard]] Scope scope() const;

  [[nodiscard]] std::shared_ptr<ClientState> with_scope(const Scope& scope) const;
  [[nodiscard]] std::shared_ptr<ClientState> with_timeout(std::chrono::milliseconds timeout) const;
  /// Ends the calls of this client, and those of its views if it is the first one.
  void close() const noexcept;

 private:
  std::shared_ptr<const SharedParts> shared_;
  View view_;
  bool is_first_;
  std::shared_ptr<const HttpCaller> caller_;
};

/// Reads the settings, checks libcurl, and makes a client that sends with it.
std::shared_ptr<ClientState> open_client(const ClientOptions& options);

}  // namespace permit::detail

#endif  // PERMIT_CLIENT_CLIENT_STATE_H
