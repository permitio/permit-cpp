#ifndef PERMIT_PROXY_CONFIG_SECRET_H
#define PERMIT_PROXY_CONFIG_SECRET_H

#include <map>
#include <optional>
#include <string>

#include <permit/models/enums.h>
#include <permit/secret.h>

namespace permit {

/// The credential that the Permit proxy adds to the requests that it sends on.
///
/// It gives the proxy config its AuthMechanism, so there is no need to set that. A text that was
/// read from a proxy config does not say if it is a token or a user name and a password. To create
/// a proxy config with it, also set the `auth_mechanism` that was read.
class ProxyConfigSecret {
 public:
  /// Makes the credential of a bearer token.
  [[nodiscard]] static ProxyConfigSecret bearer(std::string token);
  /// Makes the credential of a user name and a password. Throws std::invalid_argument if the user
  /// name holds a colon.
  [[nodiscard]] static ProxyConfigSecret basic(const std::string& username,
                                               const std::string& password);
  /// Makes a credential of headers, by their names.
  [[nodiscard]] static ProxyConfigSecret headers(std::map<std::string, std::string> headers);
  /// Makes the credential of a text that was read, such as `********` for the one that is stored.
  [[nodiscard]] static ProxyConfigSecret stored(std::string text);

  /// Returns the token, or the user name and the password with a colon between them. Not set for
  /// headers.
  [[nodiscard]] const std::optional<Secret>& text() const noexcept { return text_; }
  /// Returns the values of the headers by their names. Not set for a text.
  [[nodiscard]] const std::optional<std::map<std::string, Secret>>& header_values() const noexcept {
    return headers_;
  }
  /// Returns how the proxy sends the credential. Not set for a text that was read, and for
  /// `********`.
  [[nodiscard]] const std::optional<AuthMechanism>& mechanism() const noexcept {
    return mechanism_;
  }

  /// Compares the credentials, and not the mechanism.
  friend bool operator==(const ProxyConfigSecret& left, const ProxyConfigSecret& right) {
    return left.text_ == right.text_ && left.headers_ == right.headers_;
  }
  friend bool operator!=(const ProxyConfigSecret& left, const ProxyConfigSecret& right) {
    return !(left == right);
  }

 private:
  ProxyConfigSecret() = default;

  std::optional<Secret> text_{};
  std::optional<std::map<std::string, Secret>> headers_{};
  std::optional<AuthMechanism> mechanism_{};
};

}  // namespace permit

#endif  // PERMIT_PROXY_CONFIG_SECRET_H
