// Reads any bytes as a key of a path, as a value of a query and as a base URL. Each is either
// refused with a text that does not depend on it, or it changes nothing but its own part of a URL.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "core/call.h"
#include "core/endpoint.h"
#include "core/route.h"
#include "core/url.h"
#include "json/text.h"

namespace {

namespace detail = permit::detail;
using detail::Endpoint;

constexpr detail::Route route{"fuzz", "GET", "/v2/a/{key}/b", "", detail::Resend::never,
                              false,  false};

void require(bool condition, const char* what) {
  if (condition) return;
  std::cerr << "not true: " << what << std::endl;  // NOLINT(performance-avoid-endl): it aborts
  std::abort();
}

unsigned int hex_value(char digit) {
  return static_cast<unsigned int>(std::string_view("0123456789ABCDEF").find(digit));
}

/// Undoes percent_encode. Requires that the text has nothing that ends its part of a URL.
std::string decode(std::string_view text) {
  std::string decoded;
  while (!text.empty()) {
    if (text.front() != '%') {
      require(std::string_view("/?#&=+;:@\\ ").find(text.front()) == std::string_view::npos,
              "a separator is encoded");
      decoded += text.front();
      text.remove_prefix(1);
      continue;
    }
    require(text.size() >= 3 && hex_value(text[1]) < 16 && hex_value(text[2]) < 16,
            "an escape has two hexadecimal digits");
    decoded += static_cast<char>((hex_value(text[1]) * 16) + hex_value(text[2]));
    text.remove_prefix(3);
  }
  return decoded;
}

/// Returns the path for a key, or nothing if it is refused.
std::optional<std::string> path_for(const std::string& key, bool through_pdp) {
  try {
    return detail::expand(route, route.path, {key}, through_pdp);
  } catch (const std::invalid_argument& error) {
    const std::string_view text = error.what();
    require(
        text.substr(0, 10) == "fuzz: key " && text.size() < 100 && detail::one_line(text) == text,
        "an error names the parameter in one short line");
    return std::nullopt;
  }
}

void use_as_key(const std::string& key) {
  constexpr std::string_view before = "/v2/a/";
  constexpr std::string_view after = "/b";
  const std::optional<std::string> to_api = path_for(key, false);
  const std::optional<std::string> to_pdp = path_for(key, true);
  if (to_api) {
    require(to_api->size() > before.size() + after.size(), "a path has the key");
    const std::string segment =
        to_api->substr(before.size(), to_api->size() - before.size() - after.size());
    require(*to_api == std::string(before) + segment + std::string(after), "a key stays inside");
    require(decode(segment) == key, "a server reads the same key");
    require(key != "." && key != ".." && key.find('/') == std::string::npos,
            "a key is one segment");
  }
  if (to_pdp) {
    require(to_pdp == to_api, "the stricter rule only refuses more");
    require(key.find_first_of("\\?#") == std::string::npos, "the stricter rule");
  }
}

void use_as_query(const std::string& text) {
  detail::Query query("fuzz");
  try {
    query.add("search", text).add_attributes({{text, text}}).add("last", "1");
  } catch (const std::invalid_argument& error) {
    require(detail::one_line(error.what()) == error.what(), "the text of an error is one line");
    return;
  }
  const std::string written = detail::query_text(query);
  constexpr std::string_view first = "search=";
  constexpr std::string_view last = "&last=1";
  const std::size_t next = written.find('&');
  const std::size_t equals = written.find('=', next);
  const std::size_t end = written.find('&', equals);
  require(written.compare(0, first.size(), first) == 0 && end != std::string::npos &&
              written.substr(end) == last,
          "each value stays inside");
  const auto part = [&](std::size_t from, std::size_t to) {
    return decode(std::string_view(written).substr(from, to - from));
  };
  require(part(first.size(), next) == text, "a server reads the same value");
  require(part(next + 1, equals) == "attr_" + text, "a server reads the same name");
  require(part(equals + 1, end) == text, "a server reads the same attribute");
}

void use_as_base_url(const std::string& url) {
  try {
    const Endpoint endpoint = Endpoint::parse(Endpoint::Kind::pdp, "pdp_url", url);
    const std::string& base = endpoint.base();
    require(base.back() != '/' && url.compare(0, base.size(), base) == 0, "only slashes are cut");
    require(base.compare(0, endpoint.address().size(), endpoint.address()) == 0,
            "a base starts with its address");
    require(endpoint.address().find('@') == std::string::npos, "an address has no user");
    require(base.find_first_of("?#") == std::string::npos, "a base has no query");
    require(detail::one_line(base) == base, "a base is one line");
    require(Endpoint::parse(Endpoint::Kind::pdp, "pdp_url", base).base() == base,
            "a base is a valid base");
  } catch (const std::invalid_argument& error) {
    const std::string_view text = error.what();
    require(text.substr(0, 8) == "pdp_url " && text.size() < 100 && detail::one_line(text) == text,
            "an error names the setting in one short line");
  }
}

}  // namespace

// NOLINTNEXTLINE(readability-identifier-naming): the name that libFuzzer calls
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the fuzzer gives unsigned bytes
  const std::string text(reinterpret_cast<const char*>(data), size);
  use_as_key(text);
  use_as_query(text);
  use_as_base_url(text);
  return 0;
}
