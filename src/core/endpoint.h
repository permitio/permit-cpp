#ifndef PERMIT_CORE_ENDPOINT_H
#define PERMIT_CORE_ENDPOINT_H

#include <string>
#include <string_view>

#include "core/transport.h"

namespace permit::detail {

/// A base URL that was checked.
class Endpoint {
 public:
  enum class Kind { api, pdp };

  /// Throws std::invalid_argument for a URL that cannot be used. `setting` is the name for the
  /// error, such as `pdp_url` or `PERMIT_PDP_URL`. The text never has the URL.
  static Endpoint parse(Kind kind, std::string_view setting, std::string_view url);

  /// The URL without a slash at the end.
  [[nodiscard]] const std::string& base() const noexcept { return base_; }
  /// Scheme, host and port, for errors.
  [[nodiscard]] const std::string& address() const noexcept { return address_; }
  [[nodiscard]] Kind kind() const noexcept { return kind_; }
  [[nodiscard]] bool is_https() const noexcept { return is_https_; }
  /// localhost, 127.0.0.0/8 and [::1], also with a dot at the end.
  [[nodiscard]] bool is_loopback() const noexcept { return is_loopback_; }
  [[nodiscard]] bool is_cloud_pdp() const noexcept { return is_cloud_pdp_; }

 private:
  Endpoint() = default;

  Kind kind_ = Kind::api;
  std::string base_{};
  std::string address_{};
  bool is_https_ = false;
  bool is_loopback_ = false;
  bool is_cloud_pdp_ = false;
};

/// Returns where the requests to a server get their proxy from. A PDP on this machine is always
/// reached directly, and only `https:` URLs of other hosts use the proxy of the environment.
ProxyFrom proxy_for(const Endpoint& endpoint, bool has_proxy_in_code) noexcept;

}  // namespace permit::detail

#endif  // PERMIT_CORE_ENDPOINT_H
