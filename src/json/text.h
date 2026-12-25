#ifndef PERMIT_JSON_TEXT_H
#define PERMIT_JSON_TEXT_H

#include <string>
#include <string_view>

namespace permit::detail {

bool is_valid_utf8(std::string_view text) noexcept;

/// Returns whether the text has nothing but spaces of Unicode and control characters of ASCII, or
/// nothing at all.
bool is_blank(std::string_view text) noexcept;

/// Returns whether the text is one word of the characters `!` to `~`, so that a header can hold it.
bool is_one_word(std::string_view text) noexcept;

/// Throws std::invalid_argument "<operation>: <name> is blank", or "is not valid UTF-8".
void require_text(std::string_view operation, std::string_view name, std::string_view text);

/// Returns the text with one space in place of line breaks and other control characters that follow
/// each other. The result is valid UTF-8: U+FFFD stands for each byte that is not.
std::string one_line(std::string_view text);

}  // namespace permit::detail

#endif  // PERMIT_JSON_TEXT_H
