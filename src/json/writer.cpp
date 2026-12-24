#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

#include "json/body.h"
#include "json/number.h"
#include "json/text.h"

namespace permit {
namespace detail {
namespace {

/// Where a value is. The places are a chain on the stack, so only an error makes a text of them.
struct Place {
  const Place* parent;
  /// Null for an item of a list.
  const std::string* name;
  std::size_t index;
};

/// Returns such as `operations[3].key`, or nothing for the whole value.
std::string path_of(const Place* place) {
  if (place == nullptr) return {};
  std::string path = path_of(place->parent);
  if (place->name == nullptr) return path + '[' + std::to_string(place->index) + ']';
  if (!path.empty()) path += '.';
  return path + *place->name;
}

bool can_be_stored(const Json& number) {
  const std::string& digits = number.number_text();
  if (to_integer<std::int64_t>(digits) || to_integer<std::uint64_t>(digits)) return true;
  if (digits.find_first_of(".eE") == std::string::npos) return false;
  const double value = number.as_double();
  return value > -0x1p63 && value < 0x1p64;
}

class Writer {
 public:
  Writer(std::string_view operation, Numbers numbers, std::size_t most_levels)
      : operation_(operation), numbers_(numbers), most_levels_(most_levels) {}

  std::string write(const Json& value) && {
    add(value, nullptr);
    return std::move(out_);
  }

 private:
  void add(const Json& value, const Place* place) {
    switch (value.type()) {
      case Json::Type::null:
        out_ += "null";
        break;
      case Json::Type::boolean:
        out_ += value.as_bool() ? "true" : "false";
        break;
      case Json::Type::number:
        if (numbers_ == Numbers::stored && !can_be_stored(value)) {
          refuse(place, " is outside of -2^63 to 2^64-1. Send a larger number as a text");
        }
        out_ += value.number_text();
        break;
      case Json::Type::string:
        if (!is_valid_utf8(value.as_string())) refuse(place, " is not valid UTF-8");
        add_text(value.as_string());
        break;
      case Json::Type::array:
        add_items(value.as_array(), place);
        break;
      case Json::Type::object:
        add_members(value.as_object(), place);
        break;
    }
  }

  void add_items(const JsonArray& items, const Place* place) {
    enter(place);
    out_ += '[';
    std::size_t index = 0;
    for (const Json& item : items) {
      if (index != 0) out_ += ',';
      const Place inner{place, nullptr, index};
      add(item, &inner);
      ++index;
    }
    out_ += ']';
    --level_;
  }

  void add_members(const JsonObject& members, const Place* place) {
    enter(place);
    out_ += '{';
    std::size_t index = 0;
    for (const auto& [name, member] : members) {
      if (index != 0) out_ += ',';
      if (!is_valid_utf8(name)) refuse(place, " is not valid UTF-8", "a name in ");
      add_text(name);
      out_ += ':';
      const Place inner{place, &name, index};
      add(member, &inner);
      ++index;
    }
    out_ += '}';
    --level_;
  }

  void enter(const Place* place) {
    if (++level_ <= most_levels_) return;
    // The whole path would be as long as the value is deep.
    while (place != nullptr && place->parent != nullptr) place = place->parent;
    refuse(place, " is too deep. At most " + std::to_string(most_levels_) +
                      " levels of lists and objects are possible");
  }

  void add_text(std::string_view text) {
    out_ += '"';
    for (const char character : text) {
      switch (character) {
        case '"':
          out_ += "\\\"";
          break;
        case '\\':
          out_ += "\\\\";
          break;
        case '\b':
          out_ += "\\b";
          break;
        case '\f':
          out_ += "\\f";
          break;
        case '\n':
          out_ += "\\n";
          break;
        case '\r':
          out_ += "\\r";
          break;
        case '\t':
          out_ += "\\t";
          break;
        default:
          add_other(character);
      }
    }
    out_ += '"';
  }

  void add_other(char character) {
    constexpr std::string_view digits = "0123456789abcdef";
    const auto code = static_cast<unsigned char>(character);
    if (code >= 0x20) {
      out_ += character;
      return;
    }
    out_ += "\\u00";
    out_ += digits[code / 16U];
    out_ += digits[code % 16U];
  }

  [[noreturn]] void refuse(const Place* place, std::string_view problem,
                           std::string_view what = {}) const {
    std::string message(operation_);
    message.append(": ").append(what);
    message += place == nullptr ? "the value" : one_line(path_of(place));
    message += problem;
    throw std::invalid_argument(message);
  }

  std::string_view operation_;
  Numbers numbers_;
  std::size_t most_levels_;
  std::size_t level_ = 0;
  std::string out_{};
};

}  // namespace

std::string write_body(std::string_view operation, const Json& body, Numbers numbers) {
  constexpr std::size_t most_levels = 200;
  return Writer(operation, numbers, most_levels).write(body);
}

}  // namespace detail

std::string Json::dump() const {
  // As many as a reply can have, so that each value of the API has a text.
  constexpr std::size_t most_levels = 220;
  return detail::Writer("Json::dump", detail::Numbers::any, most_levels).write(*this);
}

}  // namespace permit
