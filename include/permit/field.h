#ifndef PERMIT_FIELD_H
#define PERMIT_FIELD_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace permit {

/// A field of a request that you can leave out.
///
/// Assign a value to send it. A field that nobody assigned is not sent, so the API keeps what it
/// has. An empty list, object or text is a value, and is sent.
///
/// With `Clearable`, `nullptr` is sent as null, and the API clears what it has.
template <class T, bool Clearable = false>
class Field {
  /// A bool takes only a bool, and an integer only an integer, so that no value changes silently.
  template <class U>
  static constexpr bool keeps_value() {
    if constexpr (std::is_same_v<T, bool>) {
      return std::is_same_v<U, bool>;
    } else if constexpr (std::is_same_v<T, std::int64_t>) {
      return std::is_integral_v<U> && !std::is_same_v<U, bool>;
    } else {
      return true;
    }
  }
  template <class U>
  static constexpr bool is_value =
      !std::is_same_v<std::decay_t<U>, Field> && !std::is_same_v<std::decay_t<U>, std::nullptr_t> &&
      !std::is_same_v<std::decay_t<U>, std::nullopt_t> && std::is_convertible_v<U, T> &&
      keeps_value<std::decay_t<U>>();
  template <class U>
  static constexpr bool is_null_value =
      Clearable && std::is_same_v<std::decay_t<U>, std::nullptr_t>;
  struct Braces {};

 public:
  /// Creates a field that is not sent.
  explicit Field() = default;

  /// Assigns a value to send. An integer above 2^63 - 1 and a null pointer throw
  /// std::invalid_argument.
  template <class U = T, std::enable_if_t<is_value<U>, int> = 0>
  Field& operator=(U&& value) {
    if constexpr (std::is_same_v<T, std::int64_t> && std::is_unsigned_v<std::decay_t<U>>) {
      if (value > static_cast<std::uint64_t>(INT64_MAX))
        throw std::invalid_argument("an integer is above 2^63 - 1");
    }
    if constexpr (std::is_pointer_v<std::remove_reference_t<U>>) {
      if (value == nullptr) throw std::invalid_argument("a text is a null pointer");
    }
    // A new value first, because `value` can be a part of the old one.
    value_ = std::optional<T>(std::forward<U>(value));
    is_set_ = true;
    return *this;
  }

  /// Makes the field one that is sent as null. Only for a field with `Clearable`.
  template <class U, std::enable_if_t<is_null_value<U>, char> = 0>
  Field& operator=(U&&) {
    value_.reset();
    is_set_ = true;
    return *this;
  }

  /// Does not compile: `{}` could mean an empty value or no value. Name the one that you want, such
  /// as `std::vector<std::string>{}`, or call `reset`.
  Field& operator=(Braces) = delete;

  /// Makes the field one that is not sent.
  void reset() noexcept {
    value_.reset();
    is_set_ = false;
  }

  /// Returns whether the field is sent, as a value or as null.
  [[nodiscard]] bool is_set() const noexcept { return is_set_; }
  /// Returns whether the field is sent as null.
  [[nodiscard]] bool is_null() const noexcept { return is_set_ && !value_; }

  /// Returns the value, or nothing if the field is null or not set.
  [[nodiscard]] const std::optional<T>& value() const noexcept { return value_; }

  /// Compares the state and the value.
  friend bool operator==(const Field& left, const Field& right) {
    return left.is_set_ == right.is_set_ && left.value_ == right.value_;
  }
  friend bool operator!=(const Field& left, const Field& right) { return !(left == right); }

 private:
  std::optional<T> value_;
  bool is_set_ = false;
};

/// A field of a request that you can leave out, set, or set to null with `nullptr`.
template <class T>
using ClearableField = Field<T, true>;

}  // namespace permit

#endif  // PERMIT_FIELD_H
