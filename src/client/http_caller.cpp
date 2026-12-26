#include "client/http_caller.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <utility>
#include <vector>

#include <permit/errors.h>
#include <permit/version.h>

#include "core/curl_transport.h"
#include "core/url.h"
#include "generated/routes.h"
#include "json/body.h"
#include "json/text.h"

namespace permit::detail {

/// The reply to get_api_key_scope.
template <>
struct Codec<Scope> {
  static constexpr std::string_view model = "APIKeyScopeRead";

  static Scope read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, model);
    std::string organization;
    in.required("organization_id", organization);
    Scope scope;
    in.optional("project_id", scope.project);
    in.optional("environment_id", scope.environment);
    if (scope.environment && !scope.project) refuse(Where{model, "project_id"}, "is missing");
    require_part("project_id", scope.project);
    require_part("environment_id", scope.environment);
    return scope;
  }

 private:
  /// A key that no path can have is a mistake of the reply, and not of the caller.
  static void require_part(std::string_view field, const std::optional<std::string>& key) {
    if (!key) return;
    try {
      require_key(std::string(model).append(".").append(field), *key, KeyRule::strict);
    } catch (const std::invalid_argument& error) {
      throw InvalidReply(error.what());
    }
  }
};

namespace {

using std::chrono::milliseconds;
using Cause = NoReply::Cause;

[[noreturn]] void refuse(const Call& call, std::string_view problem) {
  throw std::logic_error(std::string(call.route.operation).append(problem));
}

bool is_success(int status) { return status >= 200 && status < 300; }

/// Two very long times together could overflow.
milliseconds capped(milliseconds time) {
  constexpr milliseconds longest = std::chrono::hours(365 * 24);
  return std::min(time, longest);
}

const std::string& user_agent() {
  static const std::string agent = std::string("permit-cpp/")
                                       .append(permit::version)
                                       .append(" (libcurl/")
                                       .append(curl_features().version)
                                       .append(")");
  return agent;
}

std::string key_of(const Call& call, std::string_view what, const std::optional<std::string>& key) {
  if (key) return *key;
  refuse(call, std::string(" needs the ")
                   .append(what)
                   .append(", and neither the API key nor the client has one. Use with_scope"));
}

/// Returns the path of a call to the API that acts in this scope.
std::string path_in(const Call& call, const Scope& scope) {
  std::vector<std::string> keys;
  for (const std::string_view placeholder : placeholders(call.route.path)) {
    if (placeholder == "proj_id") keys.push_back(key_of(call, "project", scope.project));
    if (placeholder == "env_id") keys.push_back(key_of(call, "environment", scope.environment));
  }
  keys.insert(keys.end(), call.keys.begin(), call.keys.end());
  return expand(call.route, call.route.path, keys, false);
}

/// Returns how an attempt failed, or nothing if its end is the result.
std::optional<Retries::Failure> failure_of(const std::variant<HttpReply, NoReply>& end) {
  if (const auto* const error = std::get_if<NoReply>(&end)) return failure_of(error->cause());
  const auto& reply = std::get<HttpReply>(end);
  if (is_success(reply.status)) return std::nullopt;
  Retries::Failure failure{reply.status};
  if (reply.retry_after) {
    failure.retry_after = parse_retry_after(*reply.retry_after, std::chrono::system_clock::now());
  }
  return failure;
}

}  // namespace

HttpCaller::HttpCaller(std::shared_ptr<const SharedParts> shared, View view)
    : shared_(std::move(shared)), view_(std::move(view)) {}

void HttpCaller::require_open() const {
  if (view_.lifetime->closed()) throw std::logic_error("the client is closed");
}

bool HttpCaller::goes_to_pdp(const Call& call) const {
  return call.target == Call::Target::pdp ||
         (call.target == Call::Target::fact && shared_->settings.facts_via_pdp);
}

const Endpoint& HttpCaller::endpoint_of(const Call& call) const {
  return goes_to_pdp(call) ? shared_->settings.pdp : shared_->settings.api;
}

const SyncWait* HttpCaller::wait_of(const Call& call) const {
  const bool can_wait =
      call.target == Call::Target::fact && goes_to_pdp(call) && call.route.can_wait;
  return can_wait && view_.wait ? &*view_.wait : nullptr;
}

Deadline HttpCaller::deadline(const Call& call) const {
  const milliseconds limit =
      call.target == Call::Target::pdp ? view_.pdp_timeout : view_.api_timeout;
  const SyncWait* const sync = wait_of(call);
  const milliseconds wait = sync != nullptr ? sync->timeout : call.server_wait;
  return Deadline(capped(limit) + capped(wait));
}

std::shared_ptr<const Caller> HttpCaller::with_wait(const SyncWait& wait) const {
  require_open();
  require_wait("wait_for_sync", wait);
  if (!shared_->settings.facts_via_pdp) {
    throw std::logic_error(
        "wait_for_sync needs ClientOptions::facts_via_pdp, because only the PDP container can "
        "wait");
  }
  View view = view_;
  view.wait = wait;
  view.must_wait = true;
  const std::optional<SyncWait>& of_the_client = shared_->settings.wait_for_sync;
  if (!wait.policy && of_the_client) view.wait->policy = of_the_client->policy;
  return std::make_shared<const HttpCaller>(shared_, std::move(view));
}

Reply HttpCaller::send(const Call& call, const Deadline& deadline) const {
  require_open();
  return send_next(call, deadline);
}

Reply HttpCaller::send_next(const Call& call, const Deadline& deadline) const {
  refuse_what_the_pdp_cannot_do(call);
  const HttpRequest request = request_for(call, deadline);
  return result_of(call, deadline, attempts(call, request, deadline));
}

void HttpCaller::refuse_what_the_pdp_cannot_do(const Call& call) const {
  if (call.target != Call::Target::fact || !goes_to_pdp(call)) return;
  if (view_.is_in_other_scope) {
    refuse(call,
           ": a client from with_scope cannot send facts through the PDP, which acts in the "
           "environment of its own API key. Use a client without facts_via_pdp for another scope");
  }
  if (view_.must_wait && !call.route.can_wait) {
    refuse(call, ": the PDP cannot wait for this call. Make it without wait_for_sync");
  }
}

HttpRequest HttpCaller::request_for(const Call& call, const Deadline& deadline) const {
  const bool to_pdp = goes_to_pdp(call);
  const bool needs_scope = !to_pdp && call.target != Call::Target::api;
  std::string path;
  if (needs_scope) {
    // Finds a wrong key before a lookup that would be in vain.
    static_cast<void>(path_in(call, Scope("project", "environment")));
  } else {
    const bool is_fact = call.target == Call::Target::fact;
    path = expand(call.route, is_fact ? call.route.container_path : call.route.path, call.keys,
                  to_pdp);
  }

  HttpRequest request;
  request.method = call.route.method;
  if (call.body) {
    // A check stores nothing. A fact is stored, also if it goes through the PDP.
    const bool is_stored = call.target != Call::Target::pdp;
    request.body =
        write_body(call.route.operation, *call.body, is_stored ? Numbers::stored : Numbers::any);
  }
  if (call.bearer && !is_one_word(call.bearer->reveal())) {
    throw std::invalid_argument(
        std::string(call.route.operation)
            .append(": elements_token is empty or has a space or a line break"));
  }

  if (needs_scope) path = path_in(call, scope(deadline));
  request.url = endpoint_of(call).base() + path;
  const std::string query = query_text(call.query);
  if (!query.empty()) request.url.append("?").append(query);
  request.headers = headers_for(call);
  return request;
}

Headers HttpCaller::headers_for(const Call& call) const {
  const std::string& key = call.bearer ? call.bearer->reveal() : shared_->settings.api_key;
  Headers headers{{"Authorization", "Bearer " + key}, {"Accept", "application/json"}};
  if (call.body) headers.emplace_back("Content-Type", "application/json");
  headers.emplace_back("User-Agent", user_agent());
  headers.emplace_back("X-Permit-Sdk-Language", "cpp");
  headers.emplace_back("X-Permit-Sdk-Version", std::string("cpp:").append(permit::version));
  headers.insert(headers.end(), call.headers.begin(), call.headers.end());
  if (const SyncWait* const wait = wait_of(call)) {
    headers.emplace_back("X-Wait-Timeout", seconds_text(wait->timeout));
    if (wait->policy) {
      headers.emplace_back("X-Timeout-Policy",
                           wait->policy == SyncPolicy::fail ? "fail" : "ignore");
    }
  }
  return headers;
}

std::variant<HttpReply, NoReply> HttpCaller::attempt(const Call& call, int number,
                                                     const HttpRequest& request,
                                                     const Deadline& deadline) const {
  const auto start = Deadline::Clock::now();
  const bool to_pdp = goes_to_pdp(call);
  const auto shown = [&] {
    const auto took = std::chrono::duration_cast<milliseconds>(Deadline::Clock::now() - start);
    return Attempt{call.route, to_pdp, number, took};
  };
  try {
    Transport& transport = to_pdp ? *shared_->pdp : *shared_->api;
    HttpReply reply = transport.send(request, deadline, *view_.lifetime);
    shared_->log.reply(shown(), reply.status);
    return reply;
  } catch (const NoReply& error) {
    shared_->log.no_reply(shown(), error.cause());
    return error;
  }
}

HttpCaller::Outcome HttpCaller::attempts(const Call& call, const HttpRequest& request,
                                         const Deadline& deadline) const {
  bool unclear = false;
  for (int number = 1;; ++number) {
    Outcome outcome{attempt(call, number, request, deadline), unclear};
    const std::optional<Retries::Failure> failure = failure_of(outcome.last);
    if (!failure) return outcome;
    const std::optional<milliseconds> wait =
        shared_->retries.next(call.route.resend, number, *failure, unclear);
    if (!wait) return outcome;
    if (*wait >= deadline.left()) {
      outcome.next_attempt_in = wait;
      return outcome;
    }
    unclear = unclear || is_unclear(*failure);
    view_.lifetime->wait_until(Deadline::Clock::now() + *wait);
    if (view_.lifetime->closed()) {
      return {NoReply(Cause::closed, "the client was closed"), unclear};
    }
  }
}

Reply HttpCaller::result_of(const Call& call, const Deadline& deadline, Outcome outcome) const {
  if (const auto* const error = std::get_if<NoReply>(&outcome.last)) {
    throw_no_reply(call, *error, deadline);
  }
  auto& reply = std::get<HttpReply>(outcome.last);
  if (is_success(reply.status) || is_deleted_before(call, reply, outcome.unclear)) {
    return {reply.status, std::move(reply.body), std::move(reply.request_id)};
  }
  const Redactor redactor = redactor_for(call);
  failures_of(call, redactor).throw_status(reply);
}

Scope HttpCaller::scope(const Deadline& deadline) const {
  const Call call = Call::to_api(routes::get_api_key_scope);
  try {
    return view_.scope->get(deadline, *view_.lifetime,
                            [&] { return look_up_scope(call, deadline); });
  } catch (const NoReply& error) {
    throw_no_reply(call, error, deadline);
  }
}

std::variant<Scope, CallFailed> HttpCaller::look_up_scope(const Call& call,
                                                          const Deadline& deadline) const {
  const Outcome outcome = attempts(call, request_for(call, deadline), deadline);
  try {
    return decode<Scope>(call, result_of(call, deadline, outcome));
  } catch (const Error&) {
    const auto* const error = std::get_if<NoReply>(&outcome.last);
    const bool only_this_caller =
        error != nullptr && (error->cause() == Cause::timeout || error->cause() == Cause::closed);
    return CallFailed{std::current_exception(), only_this_caller, outcome.next_attempt_in};
  }
}

Redactor HttpCaller::redactor_for(const Call& call) const {
  return Redactor(secrets_of(call, shared_->settings.secrets));
}

Failures HttpCaller::failures_of(const Call& call, const Redactor& redactor) const {
  const Endpoint& endpoint = endpoint_of(call);
  return {call.route, endpoint, redactor, goes_to_pdp(call),
          proxy_for(endpoint, !shared_->settings.proxy.empty())};
}

void HttpCaller::throw_no_reply(const Call& call, const NoReply& error,
                                const Deadline& deadline) const {
  const Redactor redactor = redactor_for(call);
  failures_of(call, redactor).throw_no_reply(error, deadline);
}

UnexpectedResponseError HttpCaller::unexpected(const Call& call, const Reply& reply,
                                               std::string_view problem) const {
  const Redactor redactor = redactor_for(call);
  return failures_of(call, redactor).unexpected(reply.status, reply.request_id, problem);
}

}  // namespace permit::detail
