#ifndef PERMIT_CORE_REDACTOR_H
#define PERMIT_CORE_REDACTOR_H

#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <permit/json.h>

#include "core/call.h"

namespace permit::detail {

/// Hides the secrets of one call in every text that leaves the SDK.
///
/// It finds each secret as it is, as in JSON, percent-encoded and with spaces for its line breaks,
/// and no copy that was changed in another way. It also hides each key that starts with
/// `permit_key_`, and what follows `Authorization` or `Bearer`.
class Redactor {
 public:
  /// Hides the secrets at any length, except blank ones.
  explicit Redactor(const std::vector<std::string>& secrets);

  /// Returns one line of at most 1024 bytes without secrets and control characters. It cuts no
  /// character. Cleaning a line again changes nothing.
  [[nodiscard]] std::string clean(std::string_view text) const;
  /// Returns the value with every text and name cleaned, or null if it has more than about 64,000
  /// bytes or more than 50 levels. A number that has a secret in it becomes the mark.
  [[nodiscard]] Json clean_json(const Json& value) const;

 private:
  class JsonCopy;
  struct LongestFirst {
    bool operator()(const std::string& left, const std::string& right) const {
      return left.size() != right.size() ? left.size() > right.size() : left < right;
    }
  };

  [[nodiscard]] std::string hide_secrets(std::string_view text) const;

  /// Each secret in each form. A secret inside a longer one leaves nothing of it.
  std::set<std::string, LongestFirst> forms_{};
  /// The first character of each form and of the mark.
  std::string first_characters_{};
};

/// Returns every text that no error of this call may show. `own` are the secrets of the client: its
/// API key, and the user name and the password of its proxy.
///
/// A possible secret counts from 8 bytes, because hiding a shorter one would garble an error. For a
/// value such as `Bearer abc`, the part after the scheme is a secret by itself too.
std::vector<std::string> secrets_of(const Call& call, const std::vector<std::string>& own);

}  // namespace permit::detail

#endif  // PERMIT_CORE_REDACTOR_H
