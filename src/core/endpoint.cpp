#include "core/endpoint.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>

#include "json/number.h"

namespace permit::detail {
namespace {

constexpr std::string_view cloud_pdp = "cloudpdp.api.permit.io";

bool is_digit(char character) noexcept { return character >= '0' && character <= '9'; }

char to_lower(char character) noexcept {
  return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a')
                                              : character;
}

std::string lower(std::string_view text) {
  std::string result(text);
  std::transform(result.begin(), result.end(), result.begin(), to_lower);
  return result;
}

/// Takes the text up to one of `ends`, or all of it.
std::string_view take_until(std::string_view& text, std::string_view ends) {
  const std::size_t size = std::min(text.find_first_of(ends), text.size());
  const std::string_view taken = text.substr(0, size);
  text.remove_prefix(size);
  return taken;
}

/// Returns whether the text has only characters that can stand in a URL as they are.
bool has_only_url_characters(std::string_view url) {
  return std::all_of(url.begin(), url.end(), [](char character) {
    return character > ' ' && character <= '~' &&
           std::string_view("\\\"<>^`{|}").find(character) == std::string_view::npos;
  });
}

bool is_port(std::string_view digits) {
  const std::optional<int> port = to_integer<int>(digits);
  return port && *port >= 1 && *port <= 65'535;
}

bool is_host_name(std::string_view host) {
  constexpr std::string_view marks = "-._";
  return !host.empty() && host.front() != '.' && host.back() != '.' &&
         host.find("..") == std::string_view::npos &&
         std::all_of(host.begin(), host.end(), [&](char character) {
           const char letter = to_lower(character);
           return (letter >= 'a' && letter <= 'z') || is_digit(letter) ||
                  marks.find(letter) != std::string_view::npos;
         });
}

/// Returns whether a host is an address such as `127.0.0.1`. One with a number such as `0127` is
/// not, because libcurl reads it as octal: that is another host.
bool is_ipv4_address(std::string_view host) {
  std::size_t parts = 0;
  while (true) {
    const std::string_view part = take_until(host, ".");
    const std::optional<int> number = to_integer<int>(part);
    if (!number || !is_digit(part.front()) || *number > 255) return false;
    if (part.size() > 1 && part.front() == '0') return false;
    ++parts;
    if (host.empty()) return parts == 4;
    host.remove_prefix(1);
  }
}

/// Returns whether a host is a name or an IPv4 address. One that ends with a number has to be a
/// complete address, because libcurl reads `10.0.1` as `10.0.0.1`: that is another host.
bool is_name_or_ipv4_address(std::string_view host) {
  // A dot at the end is part of a complete name.
  if (!host.empty() && host.back() == '.') host.remove_suffix(1);
  const std::string_view last_part = host.substr(host.rfind('.') + 1);
  const bool ends_with_number = std::all_of(last_part.begin(), last_part.end(), is_digit);
  return ends_with_number ? is_ipv4_address(host) : is_host_name(host);
}

/// Returns how many of the 8 groups of an IPv6 address a part such as `2001:db8` has, or nothing if
/// it is not valid. The last two groups of an address can be written as `192.0.2.1`.
std::optional<int> groups_of(std::string_view part, bool is_end) {
  if (part.empty()) return 0;
  int groups = 0;
  while (true) {
    const std::string_view group = take_until(part, ":");
    if (is_end && part.empty() && is_ipv4_address(group)) return groups + 2;
    if (group.empty() || group.size() > 4 ||
        group.find_first_not_of("0123456789abcdefABCDEF") != std::string_view::npos) {
      return std::nullopt;
    }
    ++groups;
    if (part.empty()) return groups;
    part.remove_prefix(1);
  }
}

bool is_ipv6_address(std::string_view address) {
  const std::size_t gap = address.find("::");
  if (gap == std::string_view::npos) return groups_of(address, true) == 8;
  // The gap stands for one group of zeros or more.
  const std::optional<int> before = groups_of(address.substr(0, gap), false);
  const std::optional<int> after = groups_of(address.substr(gap + 2), true);
  return before && after && *before + *after < 8;
}

/// Returns the host of an authority such as `localhost:7766` or `[::1]`, or nothing if it is not
/// valid.
std::string_view host_of(std::string_view authority) {
  std::string_view rest = authority;
  std::string_view host;
  if (!rest.empty() && rest.front() == '[') {
    host = take_until(rest, "]");
    if (rest.empty() || !is_ipv6_address(host.substr(1))) return {};
    rest.remove_prefix(1);
    host = authority.substr(0, host.size() + 1);
  } else {
    host = take_until(rest, ":");
    if (!is_name_or_ipv4_address(host)) return {};
  }
  const bool is_valid = rest.empty() || (rest.front() == ':' && is_port(rest.substr(1)));
  return is_valid ? host : std::string_view();
}

/// Looks for a `%` that does not start an escape such as `%20`.
bool has_broken_escape(std::string_view path) {
  for (std::size_t at = path.find('%'); at != std::string_view::npos; at = path.find('%', at + 1)) {
    const std::string_view digits = path.substr(at + 1, 2);
    if (digits.size() < 2 || !to_integer<unsigned int>(digits, 16)) return true;
  }
  return false;
}

/// Looks for an empty segment and for `.` and `..` in a path that starts with a slash.
bool has_special_segment(std::string_view path) {
  while (!path.empty()) {
    path.remove_prefix(1);
    const std::string_view segment = take_until(path, "/");
    if (segment.empty() || segment == "." || segment == "..") return true;
  }
  return false;
}

bool is_this_machine(std::string_view host) {
  return host == "localhost" || host == "[::1]" ||
         (host.substr(0, 4) == "127." && is_ipv4_address(host));
}

[[noreturn]] void refuse(std::string_view setting, std::string_view problem) {
  std::string message(setting);
  message.append(" ").append(problem);
  throw std::invalid_argument(message);
}

}  // namespace

Endpoint Endpoint::parse(Kind kind, std::string_view setting, std::string_view url) {
  while (!url.empty() && url.back() == '/') url.remove_suffix(1);
  if (!has_only_url_characters(url)) {
    refuse(setting, "is not a valid URL. Check it for spaces and line breaks");
  }
  std::string_view rest = url;
  const std::string scheme = lower(take_until(rest, ":"));
  if ((scheme != "http" && scheme != "https") || rest.substr(0, 3) != "://") {
    refuse(setting, "must start with http:// or https://");
  }
  rest.remove_prefix(3);
  const std::string_view authority = take_until(rest, "/?#");
  if (authority.find('@') != std::string_view::npos) {
    refuse(setting, "must not have a user name or a password");
  }
  const std::string_view host = host_of(authority);
  if (host.empty()) refuse(setting, "needs a valid host, and a port from 1 to 65535 or none");
  if (rest.find_first_of("?#") != std::string_view::npos) {
    refuse(setting, "must not have a query or a fragment");
  }
  if (has_broken_escape(rest)) {
    refuse(setting, "has a % without two hexadecimal digits after it");
  }
  if (has_special_segment(rest)) {
    refuse(setting, "must not have an empty segment, . or .. in its path");
  }

  std::string name = lower(host);
  if (name.back() == '.') name.pop_back();

  Endpoint endpoint;
  endpoint.kind_ = kind;
  endpoint.base_ = url;
  endpoint.address_ = url.substr(0, url.size() - rest.size());
  endpoint.is_https_ = scheme == "https";
  endpoint.is_loopback_ = is_this_machine(name);
  endpoint.is_cloud_pdp_ = kind == Kind::pdp && name == cloud_pdp;
  return endpoint;
}

ProxyFrom proxy_for(const Endpoint& endpoint, bool has_proxy_in_code) noexcept {
  const bool is_local_pdp = endpoint.kind() == Endpoint::Kind::pdp && endpoint.is_loopback();
  if (has_proxy_in_code) return is_local_pdp ? ProxyFrom::nowhere : ProxyFrom::code;
  return endpoint.is_https() && !endpoint.is_loopback() ? ProxyFrom::environment
                                                        : ProxyFrom::nowhere;
}

}  // namespace permit::detail
