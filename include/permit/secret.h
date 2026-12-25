#ifndef PERMIT_SECRET_H
#define PERMIT_SECRET_H

#include <string>
#include <utility>

namespace permit {

/// A text that must not show in logs, such as the secret of an API key.
///
/// It has no stream operator and no conversion. Call reveal() where you need the text.
class Secret {
 public:
  /// Takes the text to hide.
  explicit Secret(std::string value) : value_(std::move(value)) {}

  /// Returns the text. Don't write it to a log.
  [[nodiscard]] const std::string& reveal() const noexcept { return value_; }

  friend bool operator==(const Secret& left, const Secret& right) {
    return left.value_ == right.value_;
  }
  friend bool operator!=(const Secret& left, const Secret& right) { return !(left == right); }

 private:
  std::string value_;
};

}  // namespace permit

#endif  // PERMIT_SECRET_H
