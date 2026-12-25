#ifndef PERMIT_JSON_NUMBER_H
#define PERMIT_JSON_NUMBER_H

#include <charconv>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string_view>
#include <system_error>

namespace permit::detail {

/// Returns the integer that the digits of a JSON number stand for, or nothing if they have a
/// fraction or an exponent, or if the type cannot hold it.
template <class Integer>
std::optional<Integer> to_integer(std::string_view digits, int base = 10) {
  Integer value{};
  const char* const begin = digits.data();
  const char* const end = std::next(begin, static_cast<std::ptrdiff_t>(digits.size()));
  const std::from_chars_result result = std::from_chars(begin, end, value, base);
  if (result.ec != std::errc() || result.ptr != end) return std::nullopt;
  return value;
}

}  // namespace permit::detail

#endif  // PERMIT_JSON_NUMBER_H
