#include "core/failures.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

#include <permit/errors.h>

#include "core/error_body.h"
#include "core/retries.h"
#include "json/text.h"

namespace permit::detail {
namespace {

using Cause = NoReply::Cause;

/// Returns such as `the PDP at http://localhost:7766`.
std::string server_of(const Failures& failures) {
  const std::string start = failures.through_pdp ? "the PDP at " : "the Permit API at ";
  return start + failures.redactor.clean(failures.endpoint.address());
}

/// Returns what to check on the way to the server.
std::string server_to_check(const Failures& failures) {
  if (!failures.through_pdp) return "Check the API URL, and that this machine can reach it";
  if (failures.endpoint.is_cloud_pdp()) return "Check that this machine can reach it";
  std::string check = "Check that the PDP is running, and that the PDP URL is right";
  if (failures.endpoint.is_loopback()) {
    check += ". Inside a container, localhost is that container and not its host";
  }
  return check;
}

/// Returns the first of the variables that is not empty, or null.
const char* first_set(const Environment& environment, std::initializer_list<const char*> names) {
  for (const char* const name : names) {
    const std::optional<std::string> value = environment(name);
    if (value && !value->empty()) return name;
  }
  return nullptr;
}

/// Returns what to check about a proxy that libcurl found in the environment, or nothing. It names
/// the variable and never its value, which can have a password.
std::string proxy_of_the_environment(const Environment& environment) {
  // libcurl looks at them in this order.
  const char* const proxy =
      first_set(environment, {"https_proxy", "HTTPS_PROXY", "all_proxy", "ALL_PROXY"});
  if (proxy == nullptr) return {};
  const char* const exceptions = first_set(environment, {"no_proxy", "NO_PROXY"});
  std::string check = ". The call goes through the proxy in the variable ";
  if (exceptions != nullptr) {
    if (environment(exceptions) == "*") return {};
    check = std::string(". Unless ")
                .append(exceptions)
                .append(" has this host, the call goes through the proxy in the variable ");
  }
  return check.append(proxy).append(", so check that too");
}

std::string proxy_to_check(const Failures& failures) {
  switch (failures.proxy_from) {
    case ProxyFrom::nowhere:
      break;
    case ProxyFrom::code:
      return ". The call goes through ClientOptions::proxy, so check its host and its port too";
    case ProxyFrom::environment:
      return proxy_of_the_environment(failures.environment);
  }
  return {};
}

/// Returns what to do when no reply came.
std::string what_to_check(const Failures& failures) {
  return server_to_check(failures) + proxy_to_check(failures);
}

/// For a call that went to the PDP.
std::string_view container_hint(const Route& route) {
  const bool is_fact = !route.container_path.empty();
  if (!route.container_only && !is_fact) return {};
  if (route.operation == "check_in_all_tenants") {
    return "Only the PDP container has this operation, not the cloud PDP. There, "
           "get_user_permissions without tenants gives the permissions in every tenant";
  }
  return "Only the PDP container has this operation, not the cloud PDP";
}

std::string_view pdp_hint(const Failures& failures, const HttpReply& reply) {
  switch (reply.status) {
    case 401:
    case 403:
      return failures.endpoint.is_cloud_pdp()
                 ? "Check the API key"
                 : "Check that the PDP runs with the same API key as this client";
    case 404:
      // With a body, the object is not there.
      return is_blank(reply.body) ? container_hint(failures.route) : std::string_view();
    case 405:
    case 501:
      return container_hint(failures.route);
    case 424:
      return "Permit made the change, and it did not reach the PDP within the wait";
    default:
      return {};
  }
}

/// Returns whether the API refused to approve an invite. Its text can have personal data that the
/// call does not have, so only the details have it.
bool is_refused_approval(const Failures& failures, const HttpReply& reply) {
  return failures.route.operation == "approve_user_invite" && reply.status == 400;
}

/// Returns what a user can do about an error, or nothing.
std::string_view hint_for(const Failures& failures, const HttpReply& reply, const ErrorBody& body) {
  if (failures.through_pdp) return pdp_hint(failures, reply);
  if (is_refused_approval(failures, reply)) {
    return "Check that the invite is not approved already, and that the email is that of the "
           "invite";
  }
  if (reply.status != 404 || !body.is_unknown_path) return {};
  return "If the object exists, check the API URL: the API answers an unknown path like this too";
}

/// Returns such as `body.email: not valid; body.key: too long`.
std::string summary_of(const std::vector<FieldError>& fields) {
  constexpr std::size_t most = 10;
  std::string summary;
  for (std::size_t index = 0; index < std::min(fields.size(), most); ++index) {
    const FieldError& field = fields[index];
    if (index != 0) summary += "; ";
    if (!field.location.empty()) summary.append(field.location).append(": ");
    summary += field.message;
  }
  if (fields.size() > most) {
    summary.append("; and ").append(std::to_string(fields.size() - most)).append(" more");
  }
  return summary;
}

std::optional<std::string> clean(const Redactor& redactor, const std::optional<std::string>& text) {
  if (!text) return std::nullopt;
  std::string cleaned = redactor.clean(*text);
  if (cleaned.empty()) return std::nullopt;
  return cleaned;
}

ApiErrorDetails details_of(const Redactor& redactor, const HttpReply& reply,
                           const ErrorBody& body) {
  ApiErrorDetails details;
  details.status = reply.status;
  details.code = clean(redactor, body.code);
  details.additional_info = redactor.clean_json(body.additional_info);
  details.request_id = clean(redactor, body.id);
  if (!details.request_id) details.request_id = clean(redactor, reply.request_id);
  details.errors.reserve(body.fields.size());
  for (const FieldError& field : body.fields) {
    details.errors.push_back({redactor.clean(field.location), redactor.clean(field.message),
                              clean(redactor, field.type)});
  }
  if (reply.retry_after) {
    details.retry_after = parse_retry_after(*reply.retry_after, std::chrono::system_clock::now());
  }

  details.detail = clean(redactor, body.message);
  if (details.errors.empty()) {
    if (!details.detail) details.detail = clean(redactor, body.title);
  } else {
    const std::string start = details.detail ? *details.detail + " " : "";
    details.detail = clean(redactor, start + summary_of(details.errors));
  }
  return details;
}

/// Returns such as `status 409 DUPLICATE_ENTITY: It exists (request 1a2b)`.
std::string message_of(const ApiErrorDetails& details, bool with_detail) {
  std::string message = "status " + std::to_string(details.status);
  if (details.code) message.append(" ").append(*details.code);
  if (details.detail && with_detail) message.append(": ").append(*details.detail);
  if (details.request_id) message.append(" (request ").append(*details.request_id).append(")");
  return message;
}

/// Returns a text that starts with the operation.
std::string text_of(const Failures& failures, std::string_view text) {
  return std::string(failures.route.operation).append(": ").append(text);
}

template <class ErrorOfStatus>
[[noreturn]] void raise(const std::string& operation, const std::string& message,
                        ApiErrorDetails details) {
  throw ErrorOfStatus(operation, message, std::move(details));
}

}  // namespace

void Failures::throw_status(const HttpReply& reply) const {
  const ErrorBody body = read_error_body(reply.body);
  ApiErrorDetails details = details_of(redactor, reply, body);
  if (reply.status >= 300 && reply.status < 400) {
    throw unexpected(reply.status, details.request_id,
                     through_pdp
                         ? "it is a redirect, which the SDK does not follow. Check the PDP URL"
                         : "it is a redirect, which the SDK does not follow. Check the API URL");
  }
  std::string message = text_of(*this, message_of(details, !is_refused_approval(*this, reply)));
  if (const std::string_view hint = hint_for(*this, reply, body); !hint.empty()) {
    message.append(". ").append(hint);
  }

  const std::string operation(route.operation);
  switch (reply.status) {
    case 401:
      raise<UnauthorizedError>(operation, message, std::move(details));
    case 403:
      raise<ForbiddenError>(operation, message, std::move(details));
    case 404:
      raise<NotFoundError>(operation, message, std::move(details));
    case 409:
      raise<ConflictError>(operation, message, std::move(details));
    case 422:
      raise<ValidationError>(operation, message, std::move(details));
    case 429:
      raise<RateLimitError>(operation, message, std::move(details));
    default:
      break;
  }
  if (reply.status >= 500) raise<ServerError>(operation, message, std::move(details));
  raise<ApiError>(operation, message, std::move(details));
}

void Failures::throw_no_reply(const NoReply& error, const Deadline& deadline) const {
  const std::string operation(route.operation);
  const std::string server = server_of(*this);
  switch (error.cause()) {
    case Cause::timeout:
      throw TimeoutError(operation, text_of(*this, "no complete reply from " + server + " within " +
                                                       std::to_string(deadline.limit().count()) +
                                                       " ms. " + what_to_check(*this)));
    case Cause::closed:
      throw ConnectionError(operation,
                            text_of(*this, "the client was closed before " + server + " replied"));
    case Cause::proxy_password:
      throw ConnectionError(
          operation,
          text_of(*this, "no reply from " + server +
                             " (status 407 of the proxy). Check the user name and the password in "
                             "ClientOptions::proxy, or in the variable https_proxy"));
    case Cause::too_large:
      throw unexpected(error.status(), std::nullopt, error.what());
    case Cause::not_sent:
    case Cause::lost:
      break;
  }
  throw ConnectionError(
      operation, text_of(*this, "no reply from " + server + " (" + redactor.clean(error.what()) +
                                    "). " + what_to_check(*this)));
}

UnexpectedResponseError Failures::unexpected(int status,
                                             const std::optional<std::string>& request_id,
                                             std::string_view problem) const {
  std::string message = "unexpected reply with status " + std::to_string(status) + " from ";
  message.append(server_of(*this)).append(": ").append(redactor.clean(problem));
  return {std::string(route.operation), text_of(*this, message), status,
          clean(redactor, request_id)};
}

}  // namespace permit::detail
