#ifndef PERMIT_CLIENT_SETTINGS_H
#define PERMIT_CLIENT_SETTINGS_H

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <permit/client_options.h>
#include <permit/json.h>

#include "core/endpoint.h"

namespace permit::detail {

/// Reads one variable of the environment, or nothing if there is none with this name.
using Environment = std::function<std::optional<std::string>(const char* name)>;
/// Reads a variable of this process.
std::optional<std::string> read_variable(const char* name);

/// What a client works with: the options, the environment and the defaults, put together and
/// checked.
struct Settings {
  std::string api_key;
  Endpoint api;
  Endpoint pdp;
  std::chrono::milliseconds api_timeout{0};
  std::chrono::milliseconds pdp_timeout{0};
  RetryPolicy retry{};
  std::optional<Scope> scope{};
  std::optional<std::string> default_tenant{};
  JsonObject context{};
  bool facts_via_pdp = false;
  std::optional<SyncWait> wait_for_sync{};
  std::optional<std::string> ca_file{};
  /// Empty without a proxy in code.
  std::string proxy{};
  bool has_https_proxy = false;
  /// What no error may show: the API key, and the user name and the password of the proxy.
  std::vector<std::string> secrets{};
  Logger logger{};
  /// What the logger gets when the client is built.
  std::vector<std::string> warnings{};
};

/// Throws std::invalid_argument for a setting that is missing or not valid. The text names the
/// setting or the variable, and never has the value.
Settings read_settings(const ClientOptions& options, const Environment& environment);

/// Throws std::invalid_argument for a scope without a project, and for a key that is not one path
/// segment. `start` is the start of the text, such as `with_scope: `.
void require_scope(std::string_view start, const Scope& scope);

/// Throws std::invalid_argument for a time limit that is not positive. `name` starts the text.
void require_positive(std::string_view name, std::chrono::milliseconds limit);

/// Throws std::invalid_argument for a negative wait. `name` starts the text.
void require_wait(std::string_view name, const SyncWait& wait);

}  // namespace permit::detail

#endif  // PERMIT_CLIENT_SETTINGS_H
