#include "client/settings.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <utility>

#include "core/url.h"
#include "json/body.h"
#include "json/number.h"
#include "json/text.h"

namespace permit::detail {
namespace {

using std::chrono::milliseconds;

[[noreturn]] void refuse(std::string_view name, std::string_view problem) {
  std::string message(name);
  message.append(" ").append(problem);
  throw std::invalid_argument(message);
}

/// A setting that also has a variable, and where its value comes from.
struct Setting {
  std::string_view name;
  std::string value;
};

/// Returns nothing if neither the code nor the environment has the setting. An empty variable
/// counts as not set.
std::optional<Setting> find(std::string_view name, const std::optional<std::string>& in_code,
                            const char* variable, const Environment& environment) {
  if (in_code) return Setting{name, *in_code};
  std::optional<std::string> value = environment(variable);
  if (!value || value->empty()) return std::nullopt;
  return Setting{variable, std::move(*value)};
}

std::string read_api_key(const ClientOptions& options, const Environment& environment) {
  std::optional<Setting> key =
      find("ClientOptions::api_key", options.api_key, "PERMIT_API_KEY", environment);
  if (!key) {
    throw std::invalid_argument(
        "There is no API key. Set ClientOptions::api_key, or PERMIT_API_KEY");
  }
  if (!is_one_word(key->value)) {
    refuse(key->name,
           "is empty, or has a space, a line break or another character that no key has");
  }
  return std::move(key->value);
}

Endpoint read_api_url(const ClientOptions& options, const Environment& environment) {
  const Setting url = find("ClientOptions::api_url", options.api_url, "PERMIT_API_URL", environment)
                          .value_or(Setting{"The API URL", "https://api.permit.io"});
  return Endpoint::parse(Endpoint::Kind::api, url.name, url.value);
}

Endpoint read_pdp_url(const ClientOptions& options, const Environment& environment) {
  const Setting url = find("ClientOptions::pdp_url", options.pdp_url, "PERMIT_PDP_URL", environment)
                          .value_or(Setting{"The PDP URL", "http://localhost:7766"});
  return Endpoint::parse(Endpoint::Kind::pdp, url.name, url.value);
}

void check_retry(const RetryPolicy& retry) {
  if (retry.max_retries < 0) refuse("ClientOptions::retry.max_retries", "is negative");
  if (retry.max_backoff < milliseconds::zero() || retry.max_backoff > std::chrono::hours(1)) {
    refuse("ClientOptions::retry.max_backoff", "is not between 0 and 1 hour");
  }
}

void check_default_tenant(const std::optional<std::string>& tenant) {
  constexpr std::string_view name = "ClientOptions::default_tenant";
  if (!tenant) return;
  if (is_blank(*tenant)) refuse(name, "is blank. With std::nullopt there is no default tenant");
  if (!is_valid_utf8(*tenant)) refuse(name, "is not valid UTF-8");
}

/// Refuses a context that no check could send.
void check_context(const JsonObject& context) {
  static_cast<void>(write_body("ClientOptions", JsonObject{{"context", context}}, Numbers::any));
}

void check_ca_file(const std::optional<std::string>& path) {
  if (!path) return;
  std::ifstream file(*path, std::ios::binary);
  // Some systems open a folder too, and fail only when it is read.
  if (!file || file.peek() == std::ifstream::traits_type::eof()) {
    refuse("ClientOptions::ca_file", "cannot be read, or is empty");
  }
}

constexpr std::string_view proxy_name = "ClientOptions::proxy";

/// Decodes a user name or a password of the proxy.
std::string percent_decode(std::string_view text) {
  std::string decoded;
  while (!text.empty()) {
    unsigned int byte = static_cast<unsigned char>(text.front());
    std::size_t size = 1;
    if (byte == '%') {
      size = 3;
      const auto code = to_integer<unsigned int>(text.substr(1, 2), 16);
      if (text.size() < size || !code) {
        refuse(proxy_name, "has a % without two hexadecimal digits after it");
      }
      byte = *code;
    }
    if (byte < 0x20 || byte == 0x7F) {
      refuse(proxy_name, "has a control character in its user name or password");
    }
    decoded += static_cast<char>(byte);
    text.remove_prefix(size);
  }
  return decoded;
}

/// Reads the URL of the proxy. Its user name and its password are secrets.
void read_proxy(std::string url, Settings& settings) {
  const std::size_t scheme = url.find("://");
  const std::size_t start = scheme == std::string::npos ? 0 : scheme + 3;
  const std::size_t at = url.rfind('@');
  std::string user;
  if (at != std::string::npos && at >= start) {
    user = url.substr(start, at - start);
    url.erase(start, user.size() + 1);
    if (!is_one_word(user) || user.find_first_of("/?#@") != std::string::npos) {
      refuse(proxy_name, "needs its user name and password percent-encoded");
    }
    const std::size_t colon = std::min(user.find(':'), user.size());
    settings.secrets.push_back(percent_decode(std::string_view(user).substr(0, colon)));
    if (colon < user.size()) {
      settings.secrets.push_back(percent_decode(std::string_view(user).substr(colon + 1)));
    }
    user += '@';
  }
  const Endpoint server = Endpoint::parse(Endpoint::Kind::api, proxy_name, url);
  if (server.base() != server.address()) refuse(proxy_name, "must not have a path");
  settings.proxy = std::string(server.base()).insert(start, user);
  settings.has_https_proxy = server.is_https();
}

std::vector<std::string> warnings_of(const Settings& settings) {
  std::vector<std::string> warnings;
  if (!settings.api.is_https() && !settings.api.is_loopback()) {
    warnings.emplace_back(
        "The API URL starts with http:, so everybody on the way can read the API key. Use https:");
  }
  if (settings.facts_via_pdp && settings.pdp.is_cloud_pdp()) {
    warnings.emplace_back(
        "ClientOptions::facts_via_pdp needs a PDP container, and the PDP URL is that of the cloud "
        "PDP, which does not take facts");
  }
  return warnings;
}

}  // namespace

std::optional<std::string> read_variable(const char* name) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): it is safe as long as nobody changes the environment.
  const char* const value = std::getenv(name);
  if (value == nullptr) return std::nullopt;
  return value;
}

void require_scope(std::string_view start, const Scope& scope) {
  const auto check = [&](std::string_view name, const std::string& key) {
    require_key(std::string(start).append(name), key, KeyRule::strict);
  };
  if (!scope.project) refuse(std::string(start) + "project", "is not set");
  check("project", *scope.project);
  if (scope.environment) check("environment", *scope.environment);
}

void require_positive(std::string_view name, milliseconds limit) {
  if (limit <= milliseconds::zero()) refuse(name, "is not positive");
}

void require_wait(std::string_view name, const SyncWait& wait) {
  if (wait.timeout < milliseconds::zero()) refuse(name, "has a negative time");
}

Settings read_settings(const ClientOptions& options, const Environment& environment) {
  Settings settings{read_api_key(options, environment), read_api_url(options, environment),
                    read_pdp_url(options, environment)};
  settings.secrets.push_back(settings.api_key);

  require_positive("ClientOptions::timeout", options.timeout);
  settings.api_timeout = options.api_timeout.value_or(options.timeout);
  require_positive("ClientOptions::api_timeout", settings.api_timeout);
  settings.pdp_timeout = options.pdp_timeout.value_or(options.timeout);
  require_positive("ClientOptions::pdp_timeout", settings.pdp_timeout);
  check_retry(options.retry);
  settings.retry = options.retry;

  if (options.scope) require_scope("ClientOptions::scope.", *options.scope);
  settings.scope = options.scope;
  check_default_tenant(options.default_tenant);
  settings.default_tenant = options.default_tenant;
  check_context(options.context);
  settings.context = options.context;

  if (options.wait_for_sync) {
    constexpr std::string_view name = "ClientOptions::wait_for_sync";
    if (!options.facts_via_pdp) {
      refuse(name, "needs ClientOptions::facts_via_pdp, because only the PDP container can wait");
    }
    require_wait(name, *options.wait_for_sync);
  }
  settings.facts_via_pdp = options.facts_via_pdp;
  settings.wait_for_sync = options.wait_for_sync;

  check_ca_file(options.ca_file);
  settings.ca_file = options.ca_file;
  if (options.proxy) read_proxy(*options.proxy, settings);
  settings.logger = options.logger;
  settings.warnings = warnings_of(settings);
  return settings;
}

}  // namespace permit::detail
