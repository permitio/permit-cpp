#include "json/text.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>

namespace permit::detail {
namespace {

constexpr char32_t not_a_character = 0xFFFFFFFF;
constexpr std::string_view replacement = "\xEF\xBF\xBD";

/// One character of a text, or one byte that belongs to none.
struct Character {
  char32_t code = not_a_character;
  std::size_t size = 1;
};

/// What the first byte of a character of 2, 3 or 4 bytes looks like.
struct Form {
  char32_t mask;
  char32_t lead;
  /// Smaller characters have a shorter form.
  char32_t least;
};
constexpr std::array<Form, 3> forms{
    {{0xE0, 0xC0, 0x80}, {0xF0, 0xE0, 0x800}, {0xF8, 0xF0, 0x10000}}};

char32_t byte_at(std::string_view text, std::size_t index) noexcept {
  return static_cast<unsigned char>(text[index]);
}

/// Returns the first character of a text that is not empty.
Character first_character(std::string_view text) noexcept {
  const char32_t first = byte_at(text, 0);
  if (first < 0x80) return {first, 1};
  std::size_t size = 1;
  for (const Form& form : forms) {
    ++size;
    if ((first & form.mask) != form.lead) continue;
    if (text.size() < size) return {};
    char32_t code = first & ~form.mask;
    for (std::size_t index = 1; index < size; ++index) {
      const char32_t next = byte_at(text, index);
      if ((next & 0xC0) != 0x80) return {};
      code = (code << 6) | (next & 0x3F);
    }
    const bool is_surrogate = code >= 0xD800 && code <= 0xDFFF;
    if (code < form.least || code > 0x10FFFF || is_surrogate) return {};
    return {code, size};
  }
  return {};
}

bool is_line_separator(char32_t code) noexcept { return code == 0x2028 || code == 0x2029; }

bool is_control(char32_t code) noexcept {
  return code < 0x20 || (code >= 0x7F && code < 0xA0) || is_line_separator(code);
}

/// Spaces are the characters that Unicode calls White_Space.
bool is_space_or_control(char32_t code) noexcept {
  if (code < 0x80) return code <= 0x20 || code == 0x7F;
  return code == 0x85 || code == 0xA0 || code == 0x1680 || (code >= 0x2000 && code <= 0x200A) ||
         is_line_separator(code) || code == 0x202F || code == 0x205F || code == 0x3000;
}

}  // namespace

bool is_valid_utf8(std::string_view text) noexcept {
  while (!text.empty()) {
    const Character character = first_character(text);
    if (character.code == not_a_character) return false;
    text.remove_prefix(character.size);
  }
  return true;
}

bool is_blank(std::string_view text) noexcept {
  while (!text.empty()) {
    const Character character = first_character(text);
    if (!is_space_or_control(character.code)) return false;
    text.remove_prefix(character.size);
  }
  return true;
}

bool is_one_word(std::string_view text) noexcept {
  return !text.empty() && std::all_of(text.begin(), text.end(), [](char character) {
    return character >= '!' && character <= '~';
  });
}

void require_text(std::string_view operation, std::string_view name, std::string_view text) {
  const auto refuse = [&](std::string_view problem) {
    std::string message(operation);
    message.append(": ").append(name).append(problem);
    throw std::invalid_argument(message);
  };
  if (is_blank(text)) refuse(" is blank");
  if (!is_valid_utf8(text)) refuse(" is not valid UTF-8");
}

std::string one_line(std::string_view text) {
  std::string line;
  line.reserve(text.size());
  bool after_control = false;
  while (!text.empty()) {
    const Character character = first_character(text);
    const bool control = is_control(character.code);
    if (character.code == not_a_character) {
      line += replacement;
    } else if (!control) {
      line += text.substr(0, character.size);
    } else if (!after_control) {
      line += ' ';
    }
    after_control = control;
    text.remove_prefix(character.size);
  }
  return line;
}

}  // namespace permit::detail
