#include "core/url.h"

#include <cstddef>
#include <stdexcept>

#include "json/text.h"

namespace permit::detail {
namespace {

/// The characters that a URL can have at every place.
bool is_unreserved(char character) {
  return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
         (character >= '0' && character <= '9') ||
         std::string_view("-._~").find(character) != std::string_view::npos;
}

bool is_hex_digit(char character) {
  return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'F') ||
         (character >= 'a' && character <= 'f');
}

/// Looks for U+0000 to U+001F and U+007F to U+009F in a text that is valid UTF-8.
bool has_control_character(std::string_view text) {
  bool after_c2 = false;
  for (const char character : text) {
    const auto byte = static_cast<unsigned char>(character);
    if (byte < 0x20 || byte == 0x7F || (after_c2 && byte < 0xA0)) return true;
    after_c2 = byte == 0xC2;
  }
  return false;
}

/// Looks for `.` and `..`, also between backslashes.
bool has_dot_segment(std::string_view key) {
  while (true) {
    const std::size_t end = key.find('\\');
    const std::string_view part = key.substr(0, end);
    if (part == "." || part == "..") return true;
    if (end == std::string_view::npos) return false;
    key.remove_prefix(end + 1);
  }
}

bool has_percent_escape(std::string_view key) {
  for (std::size_t at = key.find('%'); at != std::string_view::npos; at = key.find('%', at + 1)) {
    if (at + 2 < key.size() && is_hex_digit(key[at + 1]) && is_hex_digit(key[at + 2])) return true;
  }
  return false;
}

/// Returns what is wrong with a key, or nothing.
std::string_view problem_of(std::string_view key, KeyRule rule) {
  if (is_blank(key)) return "is blank";
  if (!is_valid_utf8(key)) return "is not valid UTF-8";
  if (has_control_character(key)) return "has a control character, such as a line break";
  if (key.find('/') != std::string_view::npos) return "has a slash. A key is one segment of a path";
  if (has_dot_segment(key)) return "has a segment . or .. of a path. A key is only its name or ID";
  if (rule == KeyRule::api) return {};
  if (key.find_first_of("\\?#") != std::string_view::npos) {
    return "has one of \\ ? #, which can change the path";
  }
  if (has_percent_escape(key)) return "has a percent escape such as %2F, which can change the path";
  if (key.back() == ';') return "has a semicolon at the end, which can change the path";
  return {};
}

}  // namespace

void require_key(std::string_view name, std::string_view key, KeyRule rule) {
  const std::string_view problem = problem_of(key, rule);
  if (problem.empty()) return;
  std::string message(name);
  message.append(" ").append(problem);
  throw std::invalid_argument(message);
}

std::vector<std::string_view> placeholders(std::string_view path) {
  std::vector<std::string_view> names;
  std::size_t begin = path.find('{');
  while (begin != std::string_view::npos) {
    const std::size_t end = path.find('}', begin);
    names.push_back(path.substr(begin + 1, end - begin - 1));
    begin = path.find('{', end);
  }
  return names;
}

std::string percent_encode(std::string_view text) {
  constexpr std::string_view digits = "0123456789ABCDEF";
  std::string encoded;
  encoded.reserve(text.size());
  for (const char character : text) {
    if (is_unreserved(character)) {
      encoded += character;
      continue;
    }
    const auto byte = static_cast<unsigned char>(character);
    encoded += '%';
    encoded += digits[byte / 16U];
    encoded += digits[byte % 16U];
  }
  return encoded;
}

std::string expand(const Route& route, std::string_view path, const std::vector<std::string>& keys,
                   bool through_pdp) {
  const std::vector<std::string_view> names = placeholders(path);
  if (names.size() != keys.size()) {
    throw std::logic_error(std::string(route.operation) + ": the path needs " +
                           std::to_string(names.size()) + " keys and got " +
                           std::to_string(keys.size()));
  }
  std::string expanded;
  std::size_t rest = 0;
  for (std::size_t index = 0; index < names.size(); ++index) {
    std::string name(route.operation);
    name.append(": ").append(names[index]);
    require_key(name, keys[index], through_pdp ? KeyRule::strict : KeyRule::api);

    const std::size_t begin = path.find('{', rest);
    expanded.append(path.substr(rest, begin - rest)).append(percent_encode(keys[index]));
    rest = begin + names[index].size() + 2;
  }
  return expanded.append(path.substr(rest));
}

std::string query_text(const Query& query) {
  std::string text;
  for (const auto& [name, value] : query.items()) {
    if (!text.empty()) text += '&';
    text.append(percent_encode(name)).append("=").append(percent_encode(value));
  }
  return text;
}

}  // namespace permit::detail
