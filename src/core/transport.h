#ifndef PERMIT_CORE_TRANSPORT_H
#define PERMIT_CORE_TRANSPORT_H

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/deadline.h"
#include "core/lifetime.h"

namespace permit::detail {

using Headers = std::vector<std::pair<std::string, std::string>>;

struct HttpRequest {
  std::string method;
  std::string url;
  Headers headers;
  std::optional<std::string> body{};
};

struct HttpReply {
  int status = 0;
  std::string body{};
  std::optional<std::string> request_id{};
  std::optional<std::string> retry_after{};
};

/// One attempt that gave no complete reply.
class NoReply : public std::runtime_error {
 public:
  enum class Cause {
    /// The request did not leave: no address, no connection, no TLS, a proxy that refused.
    not_sent,
    /// Status 407: the proxy wants a user name and a password. Never sent again.
    proxy_password,
    /// The connection broke after the request may have arrived.
    lost,
    timeout,
    closed,
    /// The body of a successful reply is larger than 64 MiB.
    too_large
  };
  /// `reason` is one of the SDK's own texts or curl_easy_strerror, never a text of the reply.
  /// `status` is the one of a reply that is too large.
  NoReply(Cause cause, const std::string& reason, int status = 0)
      : std::runtime_error(reason), cause_(cause), status_(status) {}

  [[nodiscard]] Cause cause() const noexcept { return cause_; }
  /// Returns the status of a reply that is too large, else 0.
  [[nodiscard]] int status() const noexcept { return status_; }

 private:
  Cause cause_;
  int status_;
};

/// Sends one request once. It never sends again and follows no redirect.
class Transport {
 public:
  Transport() = default;
  Transport(const Transport&) = delete;
  Transport& operator=(const Transport&) = delete;
  virtual ~Transport() = default;

  /// Returns the reply of any status, or throws NoReply. Any thread may call it.
  [[nodiscard]] virtual HttpReply send(const HttpRequest& request, const Deadline& deadline,
                                       const Lifetime& lifetime) = 0;
  /// Makes each running send() look at its lifetime.
  virtual void wake() noexcept = 0;
  /// Closes the connections that no call uses.
  virtual void close_idle() noexcept = 0;
};

/// Where the requests to a server get their proxy from.
enum class ProxyFrom {
  /// Connect directly, whatever the environment says.
  nowhere,
  /// ClientOptions::proxy.
  code,
  /// libcurl reads https_proxy, all_proxy and no_proxy.
  environment
};

/// What a CurlTransport needs to know. There is one for the API and one for the PDP.
struct TransportSettings {
  ProxyFrom proxy_from = ProxyFrom::nowhere;
  std::string proxy{};
  std::optional<std::string> ca_file{};
};

}  // namespace permit::detail

#endif  // PERMIT_CORE_TRANSPORT_H
