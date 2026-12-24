#include "core/redactor.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>

#include "core/url.h"
#include "json/number.h"
#include "json/print.h"
#include "json/text.h"

namespace permit::detail {
namespace {

constexpr std::string_view authorization = "authorization";

bool starts_with(std::string_view text, std::string_view start) {
  return text.substr(0, start.size()) == start;
}

char to_lower(char character) noexcept {
  return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                              : character;
}

/// Returns whether the text starts with a word in lower case, in any case.
bool starts_with_word(std::string_view text, std::string_view word) {
  return text.size() >= word.size() &&
         std::equal(word.begin(), word.end(), text.begin(),
                    [](char expected, char found) { return expected == to_lower(found); });
}

bool is_letter_or_digit(char character) noexcept {
  const char letter = to_lower(character);
  return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9');
}

/// Returns how many characters at the start of the text are one of these.
std::size_t count_of(std::string_view text, std::string_view characters) {
  return std::min(text.find_first_not_of(characters), text.size());
}

/// Returns the length of a scheme with the spaces after it, or 0.
std::size_t scheme_size(std::string_view text, std::initializer_list<std::string_view> schemes) {
  for (const std::string_view scheme : schemes) {
    if (!starts_with_word(text, scheme)) continue;
    const std::size_t spaces = count_of(text.substr(scheme.size()), " ");
    if (spaces != 0) return scheme.size() + spaces;
  }
  return 0;
}

/// Returns the length of a credential up to a space, a quote, a comma or a semicolon.
std::size_t value_size(std::string_view text) {
  return std::min(text.find_first_of(" \"',;"), text.size());
}

/// Returns the length of a credential with its scheme, or 0 if there is none.
std::size_t credential_size(std::string_view text,
                            std::initializer_list<std::string_view> schemes) {
  const std::size_t scheme = scheme_size(text, schemes);
  const std::size_t value = value_size(text.substr(scheme));
  return value == 0 ? value_size(text) : scheme + value;
}

/// A credential in a text: how much of it stays before the mark, and how much the mark replaces.
struct Found {
  std::size_t kept = 0;
  std::size_t hidden = 0;
};

/// Finds such as `permit_key_abc` at the start of the text.
Found find_permit_key(std::string_view text) {
  constexpr std::string_view start = "permit_key_";
  if (!starts_with(text, start)) return {};
  std::size_t end = start.size();
  while (end < text.size() &&
         (is_letter_or_digit(text[end]) || text[end] == '_' || text[end] == '-')) {
    ++end;
  }
  return {0, end == start.size() ? 0 : end};
}

/// Finds such as `Authorization: Basic abc` or `"authorization": ["abc"]` at the start of the text.
Found find_authorization(std::string_view text) {
  if (!starts_with_word(text, authorization)) return {};
  std::size_t kept = authorization.size();
  if (kept < text.size() && (text[kept] == '"' || text[kept] == '\'')) ++kept;
  kept += count_of(text.substr(kept), " ");
  if (kept == text.size() || (text[kept] != ':' && text[kept] != '=')) return {};
  ++kept;
  kept += count_of(text.substr(kept), " ");
  kept += count_of(text.substr(kept), "[\"'");
  // The bracket of the mark is no bracket of a list.
  if (starts_with(text.substr(kept - 1), redacted)) --kept;
  return {kept,
          credential_size(text.substr(kept), {"bearer", "basic", "token", "apikey", "api-key"})};
}

/// Finds such as `Bearer abc` at the start of the text.
Found find_bearer(std::string_view text) {
  const std::size_t kept = scheme_size(text, {"bearer"});
  if (kept == 0) return {};
  return {kept, credential_size(text.substr(kept), {"bearer", "basic"})};
}

/// Finds a credential that nobody named, at this place of a text on one line.
Found find_credential(std::string_view text, std::size_t at) {
  const std::string_view rest = text.substr(at);
  Found found = find_permit_key(rest);
  if (found.hidden == 0) found = find_authorization(rest);
  const bool in_word = at != 0 && (is_letter_or_digit(text[at - 1]) || text[at - 1] == '_');
  if (found.hidden == 0 && !in_word) found = find_bearer(rest);
  return found;
}

/// Hides the credentials that nobody named, in a text on one line.
std::string hide_credentials(std::string_view text) {
  constexpr std::string_view first_characters = "paAbB";
  std::string result;
  std::size_t copied = 0;
  std::size_t at = text.find_first_of(first_characters);
  while (at != std::string_view::npos) {
    const Found found = find_credential(text, at);
    if (found.hidden == 0) {
      ++at;
    } else {
      result.append(text.substr(copied, at + found.kept - copied)).append(redacted);
      at += found.kept + found.hidden;
      copied = at;
    }
    at = text.find_first_of(first_characters, at);
  }
  return result.append(text.substr(copied));
}

std::string_view strip(std::string_view text) {
  text.remove_prefix(count_of(text, " "));
  while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
  return text;
}

/// Cuts a text that is valid UTF-8.
std::string cut(std::string_view text) {
  constexpr std::size_t most = 1024;
  constexpr std::string_view mark = "...";
  if (text.size() <= most) return std::string(text);
  std::size_t end = most - mark.size();
  while ((static_cast<unsigned char>(text[end]) & 0xC0U) == 0x80U) --end;
  return std::string(text.substr(0, end)).append(mark);
}

/// Returns whether a member has a credential as its value, such as `Proxy-Authorization`.
bool is_name_of_credential(std::string_view name) {
  while (!name.empty() && static_cast<unsigned char>(name.back()) < 0x80 &&
         !is_letter_or_digit(name.back())) {
    name.remove_suffix(1);
  }
  return name.size() >= authorization.size() &&
         starts_with_word(name.substr(name.size() - authorization.size()), authorization);
}

/// Returns all digits of a number without its point and its exponent: `1.5e3` is `1500`.
std::string digits_of(std::string_view number) {
  constexpr std::int64_t most_zeros = 1000;
  const std::size_t mark = std::min(number.find_first_of("eE"), number.size());
  const std::string_view decimal = number.substr(0, mark);
  std::string digits;
  for (const char character : decimal) {
    if (is_letter_or_digit(character)) digits += character;
  }
  if (mark == number.size()) return digits;

  std::string_view exponent = number.substr(mark + 1);
  if (exponent.front() == '-') return digits;
  if (exponent.front() == '+') exponent.remove_prefix(1);
  const std::size_t point = std::min(decimal.find('.'), decimal.size() - 1);
  const auto places = static_cast<std::int64_t>(decimal.size() - 1 - point);
  const std::int64_t zeros = to_integer<std::int64_t>(exponent).value_or(most_zeros) - places;
  return digits.append(static_cast<std::size_t>(std::clamp<std::int64_t>(zeros, 0, most_zeros)),
                       '0');
}

/// Returns `abc` of `Bearer abc`, or nothing if the text has no scheme.
std::string_view without_scheme(std::string_view secret) {
  constexpr std::string_view spaces = " \t\r\n\v\f";
  secret = secret.substr(0, secret.find_last_not_of(spaces) + 1);
  secret.remove_prefix(count_of(secret, spaces));
  for (const std::string_view scheme : {"bearer", "basic", "token"}) {
    if (!starts_with_word(secret, scheme)) continue;
    const std::string_view rest = secret.substr(scheme.size());
    const std::size_t size = count_of(rest, spaces);
    if (size != 0) return rest.substr(size);
  }
  return {};
}

}  // namespace

Redactor::Redactor(const std::vector<std::string>& secrets) {
  for (const std::string& secret : secrets) {
    if (is_blank(secret)) continue;
    forms_.insert(one_line(secret));
    forms_.insert(percent_encode(secret));
    // Other bytes could be in the middle of a character, and would leave a piece of it.
    if (!is_valid_utf8(secret)) continue;
    forms_.insert(secret);
    const std::string json = Json(secret).dump();
    forms_.insert(json.substr(1, json.size() - 2));
  }
  for (const std::string& form : forms_) first_characters_ += form.front();
  first_characters_ += redacted.front();
}

std::string Redactor::hide_secrets(std::string_view text) const {
  std::string result;
  std::size_t copied = 0;
  std::size_t at = text.find_first_of(first_characters_);
  while (at != std::string_view::npos) {
    const std::string_view rest = text.substr(at);
    const auto form = std::find_if(forms_.begin(), forms_.end(), [&](const std::string& each) {
      return starts_with(rest, each);
    });
    if (starts_with(rest, redacted)) {
      // A mark that is there already stays whole, also if a short secret is in it.
      at += redacted.size();
    } else if (form == forms_.end()) {
      ++at;
    } else {
      result.append(text.substr(copied, at - copied)).append(redacted);
      at += form->size();
      copied = at;
    }
    at = text.find_first_of(first_characters_, at);
  }
  return result.append(text.substr(copied));
}

std::string Redactor::clean(std::string_view text) const {
  // Once before the line breaks go, and once after it: a server can wrap a secret at a space.
  const std::string line = hide_secrets(one_line(hide_secrets(text)));
  // The cut is last, so that it leaves no part of a secret.
  return cut(strip(hide_credentials(line)));
}

/// Copies one value. It counts what it copies.
class Redactor::JsonCopy {
 public:
  explicit JsonCopy(const Redactor& redactor) : redactor_(&redactor) {}

  /// Returns nothing if the value is too large.
  std::optional<Json> copy(const Json& value) {
    if (!take(2)) return std::nullopt;
    switch (value.type()) {
      case Json::Type::null:
      case Json::Type::boolean:
        return value;
      case Json::Type::number:
        return copy_number(value);
      case Json::Type::string:
        if (!take(value.as_string().size())) return std::nullopt;
        return redactor_->clean(value.as_string());
      case Json::Type::array:
        return copy_items(value.as_array());
      case Json::Type::object:
        return copy_members(value.as_object());
    }
    return std::nullopt;
  }

 private:
  static constexpr std::size_t most_bytes = 64'000;
  static constexpr std::size_t most_levels = 50;

  bool take(std::size_t bytes) {
    if (bytes > left_) return false;
    left_ -= bytes;
    return true;
  }

  [[nodiscard]] bool is_clean(const std::string& text) const {
    return redactor_->hide_secrets(text) == text;
  }

  std::optional<Json> copy_number(const Json& number) {
    const std::string& text = number.number_text();
    if (!take(text.size())) return std::nullopt;
    return is_clean(text) && is_clean(digits_of(text)) ? number : Json(redacted);
  }

  std::optional<Json> copy_items(const JsonArray& items) {
    if (level_ == most_levels) return std::nullopt;
    ++level_;
    JsonArray copied;
    for (const Json& item : items) {
      std::optional<Json> value = copy(item);
      if (!value) return std::nullopt;
      copied.push_back(*std::move(value));
    }
    --level_;
    return Json(std::move(copied));
  }

  std::optional<Json> copy_members(const JsonObject& members) {
    if (level_ == most_levels) return std::nullopt;
    ++level_;
    JsonObject copied;
    for (const auto& [name, member] : members) {
      if (!take(name.size())) return std::nullopt;
      std::optional<Json> value = is_name_of_credential(name) ? Json(redacted) : copy(member);
      if (!value) return std::nullopt;
      copied.emplace(redactor_->clean(name), *std::move(value));
    }
    --level_;
    return Json(std::move(copied));
  }

  const Redactor* redactor_;
  std::size_t left_ = most_bytes;
  std::size_t level_ = 0;
};

Json Redactor::clean_json(const Json& value) const {
  return JsonCopy(*this).copy(value).value_or(Json());
}

std::vector<std::string> secrets_of(const Call& call, const std::vector<std::string>& own) {
  std::vector<std::string> secrets;
  const auto add = [&](std::string_view secret, std::size_t least) {
    if (secret.size() >= least) secrets.emplace_back(secret);
    const std::string_view rest = without_scheme(secret);
    if (!rest.empty() && rest.size() >= least) secrets.emplace_back(rest);
  };
  for (const std::string& secret : own) add(secret, 1);
  if (call.bearer) add(call.bearer->reveal(), 1);
  for (const Secret& secret : call.secrets) add(secret.reveal(), 1);
  constexpr std::size_t least_of_a_possible_secret = 8;
  for (const std::string& secret : call.possible_secrets) add(secret, least_of_a_possible_secret);
  return secrets;
}

}  // namespace permit::detail
