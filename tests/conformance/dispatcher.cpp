#include "conformance/dispatcher.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string_view>
#include <typeinfo>

#include "conformance/calls.h"

namespace permit::test {
namespace {

using nlohmann::json;
using std::chrono::milliseconds;

std::string text_of(const json& value) { return Argument<std::string>::read(value); }

milliseconds time_of(const json& value) {
  return milliseconds(Argument<std::int64_t>::read(value));
}

/// What to do with each member of an object.
using Members = std::map<std::string, std::function<void(const json&)>>;

void read_members(const json& object, const std::string& owner, const Members& members) {
  if (!object.is_object()) throw UsageError(owner + " needs an object, not " + object.dump());
  for (const auto& member : object.items()) {
    const auto found = members.find(member.key());
    if (found == members.end()) throw UsageError(owner + " has no setting " + member.key());
    found->second(member.value());
  }
}

Scope scope_of(const json& setting) {
  Scope scope;
  read_members(setting, "scope",
               {{"project", [&](const json& value) { scope.project = text_of(value); }},
                {"environment", [&](const json& value) { scope.environment = text_of(value); }}});
  return scope;
}

SyncPolicy policy_of(const json& value) {
  const std::string policy = text_of(value);
  if (policy == "ignore") return SyncPolicy::ignore;
  if (policy == "fail") return SyncPolicy::fail;
  throw UsageError("wait_for_sync has no policy " + policy);
}

SyncWait wait_of(const json& setting) {
  std::optional<milliseconds> limit;
  std::optional<SyncPolicy> policy;
  read_members(setting, "wait_for_sync",
               {{"ms", [&](const json& value) { limit = time_of(value); }},
                {"policy", [&](const json& value) { policy = policy_of(value); }}});
  if (!limit) throw UsageError("wait_for_sync needs ms");
  return policy ? SyncWait(*limit, *policy) : SyncWait(*limit);
}

/// The first attempt is no retry.
int retries_of(const json& value) {
  const std::int64_t attempts = Argument<std::int64_t>::read(value);
  if (attempts < 0 || attempts > std::numeric_limits<int>::max()) throw Unsupported("typed");
  return static_cast<int>(attempts) - 1;
}

RetryPolicy retry_of(const json& setting) {
  RetryPolicy retry;
  if (setting == false) {
    retry.max_retries = 0;
  } else {
    read_members(setting, "retry",
                 {{"attempts", [&](const json& value) { retry.max_retries = retries_of(value); }},
                  {"backoff_ms", [&](const json& value) { retry.max_backoff = time_of(value); }}});
  }
  return retry;
}

std::string percent_encoded(const std::string& text) {
  constexpr std::string_view digits = "0123456789ABCDEF";
  std::string encoded;
  for (const char letter : text) {
    const auto byte = static_cast<unsigned char>(letter);
    encoded += '%';
    encoded += digits[byte / 16U];
    encoded += digits[byte % 16U];
  }
  return encoded;
}

/// The SDK takes the user name and the password of a proxy in its URL.
std::string proxy_of(const json& setting) {
  std::string url;
  std::string user;
  std::string password;
  read_members(setting, "proxy",
               {{"url", [&](const json& value) { url = text_of(value); }},
                {"user", [&](const json& value) { user = text_of(value); }},
                {"password", [&](const json& value) { password = text_of(value); }}});
  const std::size_t scheme = url.find("://");
  if (scheme == std::string::npos) throw UsageError("proxy needs url, such as http://host:3128");
  if (user.empty() && password.empty()) return url;
  return url.insert(scheme + 3, percent_encoded(user) + ":" + percent_encoded(password) + "@");
}

ClientOptions options_of(const json& settings, const Logger& logger) {
  ClientOptions options;
  read_members(
      settings, "the client",
      {{"api_key", [&](const json& value) { options.api_key = text_of(value); }},
       {"api_url", [&](const json& value) { options.api_url = text_of(value); }},
       {"pdp_url", [&](const json& value) { options.pdp_url = text_of(value); }},
       {"timeout_ms", [&](const json& value) { options.timeout = time_of(value); }},
       {"api_timeout_ms", [&](const json& value) { options.api_timeout = time_of(value); }},
       {"pdp_timeout_ms", [&](const json& value) { options.pdp_timeout = time_of(value); }},
       {"retry", [&](const json& value) { options.retry = retry_of(value); }},
       {"scope", [&](const json& value) { options.scope = scope_of(value); }},
       {"default_tenant",
        [&](const json& value) {
          options.default_tenant = std::nullopt;
          if (!value.is_null()) options.default_tenant = text_of(value);
        }},
       {"context", [&](const json& value) { options.context = Argument<JsonObject>::read(value); }},
       {"facts_via_pdp",
        [&](const json& value) { options.facts_via_pdp = Argument<bool>::read(value); }},
       {"wait_for_sync", [&](const json& value) { options.wait_for_sync = wait_of(value); }},
       {"ca_file", [&](const json& value) { options.ca_file = text_of(value); }},
       {"proxy", [&](const json& value) { options.proxy = proxy_of(value); }},
       {"log", [&](const json& value) {
          if (Argument<bool>::read(value)) options.logger = logger;
        }}});
  return options;
}

template <class E>
bool is(const std::exception& error) {
  return dynamic_cast<const E*>(&error) != nullptr;
}

std::string_view kind_of(const std::exception& error, bool closed) {
  if (is<UnauthorizedError>(error)) return "unauthorized";
  if (is<ForbiddenError>(error)) return "forbidden";
  if (is<NotFoundError>(error)) return "not_found";
  if (is<ConflictError>(error)) return "conflict";
  if (is<ValidationError>(error)) return "validation";
  if (is<RateLimitError>(error)) return "rate_limited";
  if (is<ServerError>(error)) return "server";
  if (is<ApiError>(error)) return "api";
  if (is<UnexpectedResponseError>(error)) return "unexpected_response";
  if (is<TimeoutError>(error)) return "timeout";
  if (is<ConnectionError>(error)) return closed ? "closed" : "connection";
  // The SDK documents std::logic_error itself, and not the other types under it.
  if (is<std::invalid_argument>(error) || typeid(error) == typeid(std::logic_error)) {
    return closed ? "closed" : "invalid_argument";
  }
  return "other";
}

json text_or_null(const std::optional<std::string>& text) { return text ? json(*text) : json(); }

const Calls::Call& find_call(const Calls& calls, const std::string& operation) {
  const auto found = calls.all().find(operation);
  if (found == calls.all().end()) throw UsageError("there is no operation " + operation);
  return found->second;
}

/// Makes a call, and throws UsageError if it did not read an argument, also if the call threw.
template <class Call>
auto checked(const Arguments& args, const Call& call) {
  try {
    auto result = call();
    args.require_all_read();
    return result;
  } catch (const std::exception&) {
    args.require_all_read();
    throw;
  }
}

}  // namespace

Dispatcher::Dispatcher()
    : Dispatcher([](LogLevel, std::string_view line) {
        // One text for each line, so that threads do not mix them.
        std::cerr << std::string(line).append("\n");
      }) {}

Dispatcher::Dispatcher(Logger logger) : logger_(std::move(logger)) {
  Calls calls;
  add_all(calls);
  calls_ = std::make_shared<const Calls>(std::move(calls));
}

std::vector<std::string> Dispatcher::operations() const {
  std::vector<std::string> names;
  for (const auto& call : calls_->all()) names.push_back(call.first);
  return names;
}

Handle Dispatcher::open(const json& options) const {
  return Handle(Client(options_of(options, logger_)));
}

// Callers use a Dispatcher for all of these methods, also for the two that need no state.
// NOLINTNEXTLINE(readability-convert-member-functions-to-static)
Handle Dispatcher::derive(const Handle& handle, const json& change) const {
  if (!change.is_object() || change.size() != 1) {
    throw UsageError("a copy has one change, and not " + change.dump());
  }
  const auto member = change.begin();
  const std::string& name = member.key();
  const json& value = *member;
  if (name == "scope") return Handle(handle.client().with_scope(scope_of(value)), handle.wait());
  if (name == "timeout_ms") {
    return Handle(handle.client().with_timeout(time_of(value)), handle.wait());
  }
  if (name == "wait_for_sync") {
    const SyncWait wait = wait_of(value);
    // The SDK refuses a wait here, and not in the call that waits.
    static_cast<void>(handle.client().users().wait_for_sync(wait));
    return Handle(handle.client(), wait);
  }
  // It is a setting, and a copy cannot have another one.
  if (name == "facts_via_pdp") throw Unsupported("typed");
  throw UsageError("a copy cannot change " + name);
}

json Dispatcher::dispatch(const Handle& handle, const std::string& operation, const json& args,
                          std::string* printed, std::vector<std::string>* arguments) const {
  const Calls::Call& call = find_call(*calls_, operation);
  Arguments values(args);
  const auto give_arguments = [&] {
    if (arguments != nullptr) *arguments = values.shown();
  };
  try {
    Result result = checked(values, [&] { return call.once(handle, values); });
    give_arguments();
    if (printed != nullptr) *printed = std::move(result.printed);
    return std::move(result.json);
  } catch (const std::exception&) {
    give_arguments();
    throw;
  }
}

std::pair<json, bool> Dispatcher::iterate(const Handle& handle, const std::string& operation,
                                          const json& args, std::optional<std::size_t> take) const {
  const Calls::Call& call = find_call(*calls_, operation);
  if (!call.take) throw UsageError(operation + " has no iterator");
  Arguments values(args);
  return checked(values, [&] { return call.take(handle, values, take); });
}

// NOLINTNEXTLINE(readability-convert-member-functions-to-static): as derive
json Dispatcher::failure(const std::exception& error, bool closed) const {
  json failure = {{"kind", kind_of(error, closed)},
                  {"status", nullptr},
                  {"code", nullptr},
                  {"details", nullptr},
                  {"request_id", nullptr},
                  {"message", error.what()}};
  if (const auto* api = dynamic_cast<const ApiError*>(&error)) {
    failure["status"] = api->status();
    failure["code"] = text_or_null(api->code());
    failure["details"] = Returned<Json>::write(api->details().additional_info);
    failure["request_id"] = text_or_null(api->request_id());
  } else if (const auto* reply = dynamic_cast<const UnexpectedResponseError*>(&error)) {
    failure["status"] = reply->status();
    failure["request_id"] = text_or_null(reply->request_id());
  }
  return failure;
}

}  // namespace permit::test
