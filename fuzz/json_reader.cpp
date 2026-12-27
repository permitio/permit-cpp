// Reads any bytes as the body of a reply. They are either a value that survives being written and
// read again, or an error with a text of the SDK.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "json/body.h"
#include "json/codec.h"
#include "json/print.h"
#include "json/text.h"

namespace {

using permit::Json;
namespace detail = permit::detail;

void require(bool condition, const char* what) {
  if (condition) return;
  std::cerr << "not true: " << what << std::endl;  // NOLINT(performance-avoid-endl): it aborts
  std::abort();
}

/// Returns whether the text is one of the SDK, apart from the position. Another one could have a
/// piece of the reply.
bool is_known(std::string text) {
  constexpr std::array<std::string_view, 7> known{"the body is empty",
                                                  "the body holds a NUL byte",
                                                  "the body starts with a byte order mark",
                                                  "the body is not valid JSON at byte ",
                                                  "a name is there twice",
                                                  "a number is outside of double",
                                                  "more than 220 levels"};
  if (text.find("at byte ") != std::string::npos) {
    text.erase(text.find_last_not_of("0123456789") + 1);
  }
  return std::find(known.begin(), known.end(), text) != known.end();
}

std::optional<Json> read(std::string_view body) {
  try {
    return detail::read_body(body);
  } catch (const detail::InvalidReply& error) {
    require(is_known(error.what()), "the text of an error is one of the SDK");
    return std::nullopt;
  }
}

void write_and_read(const Json& value) {
  const std::string text = value.dump();
  const std::optional<Json> again = read(text);
  require(again == value, "what is written is read as the same value");
  require(again && again->dump() == text, "what is written again is the same text");
}

/// A request has more rules than a reply.
void write_as_request(const Json& value) {
  try {
    const std::string body = detail::write_body("fuzz", value, detail::Numbers::stored);
    require(body == value.dump(), "a request has the same text as dump");
    require(Json::parse(body) == value, "a caller can read what a request can have");
  } catch (const std::invalid_argument& error) {
    require(detail::one_line(error.what()) == error.what(), "the text of an error is one line");
  }
}

}  // namespace

// NOLINTNEXTLINE(readability-identifier-naming): the name that libFuzzer calls
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the fuzzer gives unsigned bytes
  const std::string_view body(reinterpret_cast<const char*>(data), size);
  if (const std::optional<Json> value = read(body)) {
    write_and_read(*value);
    write_as_request(*value);
    const std::string line = detail::ModelText("Fuzz").add("value", *value).finish();
    require(detail::one_line(line) == line, "a printed value is one line of UTF-8");
  }
  return 0;
}
