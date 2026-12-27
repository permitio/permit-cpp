#ifndef PERMIT_CLIENT_OPTIONS_H
#define PERMIT_CLIENT_OPTIONS_H

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <permit/json.h>

namespace permit {

/// A project and an environment, by key or ID.
struct Scope {
  /// Creates one without a project. A client does not take it.
  Scope() = default;
  /// Takes a project, for calls that need no environment.
  explicit Scope(std::string project_key) : project(std::move(project_key)) {}
  /// Takes a project and an environment.
  Scope(std::string project_key, std::string environment_key)
      : project(std::move(project_key)), environment(std::move(environment_key)) {}

  /// Not set for the API key of an organization.
  std::optional<std::string> project{};
  /// Not set for the API key of an organization or a project.
  std::optional<std::string> environment{};
};

/// How often a call is sent again after a failure that can pass.
struct RetryPolicy {
  /// 0 turns retries off.
  int max_retries = 3;
  /// The longest wait between two attempts, at most one hour.
  std::chrono::milliseconds max_backoff{5000};
};

/// What the PDP answers if a change did not arrive in time.
enum class SyncPolicy {
  /// The result of the change.
  ignore,
  /// An error with status 424.
  fail
};

/// How long the PDP waits until a change of a fact counts in its decisions.
struct SyncWait {
  /// Takes the longest wait. The settings of the PDP say what happens after it.
  explicit SyncWait(std::chrono::milliseconds limit) : timeout(limit) {}
  /// Takes the longest wait, and what the PDP answers after it.
  SyncWait(std::chrono::milliseconds limit, SyncPolicy what_then)
      : timeout(limit), policy(what_then) {}

  /// The longest wait. The time limit of the call is longer by it.
  std::chrono::milliseconds timeout;
  /// What the PDP answers after it. If it is not set, the settings of the PDP decide.
  std::optional<SyncPolicy> policy{};
};

/// The level of a line for the logger.
enum class LogLevel {
  /// One attempt of a request, with its status and its time.
  debug,
  /// A setting that looks wrong.
  warning
};

/// Gets one line for each attempt of a call, and warnings about the settings.
using Logger = std::function<void(LogLevel level, std::string_view line)>;

/// The settings of a client. A setting in code wins over its environment variable.
struct ClientOptions {
  /// If it is not set, PERMIT_API_KEY.
  std::optional<std::string> api_key{};
  /// If it is not set, PERMIT_API_URL, and then https://api.permit.io.
  std::optional<std::string> api_url{};
  /// If it is not set, PERMIT_PDP_URL, and then http://localhost:7766.
  std::optional<std::string> pdp_url{};

  /// The time limit of a whole call, with its retries.
  std::chrono::milliseconds timeout{30000};
  /// Another limit for calls to the API, and for facts through the PDP.
  std::optional<std::chrono::milliseconds> api_timeout{};
  /// Another limit for checks.
  std::optional<std::chrono::milliseconds> pdp_timeout{};
  /// How often a call is sent again.
  RetryPolicy retry{};

  /// Where calls to the API act. If it is not set, the client reads the scope of the API key once.
  /// Calls to the PDP act in the environment of its own API key.
  std::optional<Scope> scope{};
  /// The tenant of a resource without one. With std::nullopt, a check without a tenant throws.
  std::optional<std::string> default_tenant = "default";
  /// Sent with every check. The context of the call wins.
  JsonObject context{};

  /// Sends the calls for users, tenants, role assignments, resource instances and relationship
  /// tuples through the PDP container, also those that only read. They act in the environment of
  /// the API key of the container, and not in `scope`.
  bool facts_via_pdp = false;
  /// How long the PDP waits until a change counts, before it answers such a call. If it is not set,
  /// the settings of the PDP decide. It needs `facts_via_pdp`.
  std::optional<SyncWait> wait_for_sync{};

  /// A PEM file with the certificates to trust, in place of those of the system. With the libcurl
  /// of macOS the certificates of the system are trusted as well.
  std::optional<std::string> ca_file{};
  /// The URL of a proxy for the API, and for a PDP on another host. A PDP on localhost is always
  /// reached directly. It wins over the environment, also over NO_PROXY. A user name and a password
  /// in it are percent-encoded. Without a port, it is 1080, or 443 for an `https:` proxy. With an
  /// `http:` URL of the API or the PDP, the proxy sees the API key.
  ///
  /// If it is not set, only `https:` URLs of other hosts use the proxy of the environment.
  std::optional<std::string> proxy{};
  /// Gets the log. Several threads can call it at the same time, and an exception from it is
  /// ignored.
  Logger logger{};
};

}  // namespace permit

#endif  // PERMIT_CLIENT_OPTIONS_H
