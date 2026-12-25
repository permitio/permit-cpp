#include "core/failures.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include <permit/errors.h>

namespace permit::test {
namespace {

using detail::Deadline;
using detail::Endpoint;
using detail::Environment;
using detail::Failures;
using detail::HttpReply;
using detail::NoReply;
using detail::ProxyFrom;
using detail::Redactor;
using detail::Resend;
using detail::Route;
using testing::AllOf;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Optional;
using testing::SizeIs;
using testing::ThrowsMessage;

constexpr const char* key = "canary-canary-canary";
constexpr Route get_user{"get_user", "GET", "/v2/users/{user_id}", "", Resend::if_failed,
                         false,      false};
constexpr Route approve{"approve_user_invite",
                        "POST",
                        "/v2/user_invites/{user_invite_id}/approve",
                        "",
                        Resend::if_refused,
                        false,
                        false};
constexpr Route all_tenants{
    "check_in_all_tenants", "POST", "/allowed/all-tenants", "", Resend::if_failed, false, true};
constexpr Route container_route{
    "list_role_assignments", "GET", "/local/role_assignments", "", Resend::if_failed, false, true};

/// The server of a call.
struct Server {
  Endpoint endpoint;
  bool is_pdp = false;
  ProxyFrom proxy_from = ProxyFrom::nowhere;
  std::map<std::string, std::string> variables{};
};
Server api() {
  return {Endpoint::parse(Endpoint::Kind::api, "api_url", "https://api.permit.io/base"), false};
}
Server pdp(const char* url = "http://localhost:7766/base") {
  return {Endpoint::parse(Endpoint::Kind::pdp, "pdp_url", url), true};
}
Server cloud_pdp() { return pdp("https://cloudpdp.api.permit.io"); }

[[noreturn]] void fail(const HttpReply& reply, const Server& server = api(),
                       const Route& route = get_user) {
  const Redactor redactor({key});
  Failures{route, server.endpoint, redactor, server.is_pdp}.throw_status(reply);
}

[[noreturn]] void fail(const NoReply& error, const Server& server) {
  const Redactor redactor({key});
  const Environment environment = [&](const char* name) -> std::optional<std::string> {
    const auto variable = server.variables.find(name);
    if (variable == server.variables.end()) return std::nullopt;
    return variable->second;
  };
  Failures{get_user, server.endpoint, redactor, server.is_pdp, server.proxy_from, environment}
      .throw_no_reply(error, Deadline(std::chrono::seconds(30)));
}

/// Returns the error of a reply, which must have exactly this type.
template <class Expected = ApiError>
ApiErrorDetails details(const HttpReply& reply) {
  try {
    fail(reply);
  } catch (const ApiError& error) {
    EXPECT_EQ(typeid(error), typeid(Expected));
    EXPECT_EQ(error.operation(), "get_user");
    return error.details();
  }
}

std::string message(const HttpReply& reply, const Server& server = api(),
                    const Route& route = get_user) {
  try {
    fail(reply, server, route);
  } catch (const Error& error) {
    return error.what();
  }
}

std::string message(const NoReply& error, const Server& server) {
  try {
    fail(error, server);
  } catch (const Error& failure) {
    return failure.what();
  }
}

TEST(FailuresTest, PicksTheTypeFromTheStatus) {
  EXPECT_EQ(details<ApiError>({400}).status, 400);
  EXPECT_EQ(details<UnauthorizedError>({401}).status, 401);
  EXPECT_EQ(details<ForbiddenError>({403}).status, 403);
  EXPECT_EQ(details<NotFoundError>({404}).status, 404);
  EXPECT_EQ(details<ApiError>({408}).status, 408);
  EXPECT_EQ(details<ConflictError>({409}).status, 409);
  EXPECT_EQ(details<ValidationError>({422}).status, 422);
  EXPECT_EQ(details<ApiError>({424}).status, 424);
  EXPECT_EQ(details<RateLimitError>({429}).status, 429);
  EXPECT_EQ(details<ServerError>({500}).status, 500);
  EXPECT_EQ(details<ServerError>({503}).status, 503);
  EXPECT_EQ(details<ServerError>({599}).status, 599);
  EXPECT_EQ(details<ApiError>({101}).status, 101);
}

TEST(FailuresTest, AReplyWithoutABodyHasOnlyItsStatus) {
  EXPECT_EQ(message({400}), "get_user: status 400");
  const ApiErrorDetails empty = details<ApiError>({400, "<html>private-text</html>"});
  EXPECT_FALSE(empty.code);
  EXPECT_FALSE(empty.detail);
  EXPECT_FALSE(empty.request_id);
  EXPECT_FALSE(empty.retry_after);
  EXPECT_THAT(empty.errors, IsEmpty());
  EXPECT_TRUE(empty.additional_info.is_null());
  EXPECT_EQ(message({400, "<html>private-text</html>"}), "get_user: status 400");
}

TEST(FailuresTest, TellsWhatTheApiSays) {
  const HttpReply reply{409,
                        R"({"id": "req-1", "title": "The title", "error_code": "DUPLICATE_ENTITY",
                            "message": "It exists", "additional_info": {"deep": [1]}})"};
  EXPECT_EQ(message(reply), "get_user: status 409 DUPLICATE_ENTITY: It exists (request req-1)");
  const ApiErrorDetails found = details<ConflictError>(reply);
  EXPECT_EQ(found.code, "DUPLICATE_ENTITY");
  EXPECT_EQ(found.detail, "It exists");
  EXPECT_EQ(found.request_id, "req-1");
  EXPECT_EQ(found.additional_info.dump(), R"({"deep":[1]})");
}

TEST(FailuresTest, TheTitleCountsWithoutAMessage) {
  EXPECT_EQ(message({400, R"({"title": "The title"})"}), "get_user: status 400: The title");
}

TEST(FailuresTest, TheRequestIdOfTheBodyWinsOverTheHeader) {
  EXPECT_EQ(details<ApiError>({400, "{}", "req-2"}).request_id, "req-2");
  EXPECT_EQ(details<ApiError>({400, R"({"id": "req-1"})", "req-2"}).request_id, "req-1");
}

TEST(FailuresTest, NamesTheFieldsThatFailed) {
  const HttpReply reply{
      422, R"({"detail": [{"loc": ["body", "email"], "msg": "not valid", "type": "value_error"},
                          {"loc": [], "msg": "too long"}]})"};
  EXPECT_EQ(message(reply), "get_user: status 422: body.email: not valid; too long");
  const ApiErrorDetails found = details<ValidationError>(reply);
  ASSERT_THAT(found.errors, SizeIs(2));
  EXPECT_EQ(found.errors[0].location, "body.email");
  EXPECT_EQ(found.errors[0].message, "not valid");
  EXPECT_EQ(found.errors[0].type, "value_error");
  EXPECT_FALSE(found.errors[1].type);

  EXPECT_EQ(message({422, R"({"message": "Wrong", "additional_info": {"reports": [
                              {"message": "no such attribute", "reference": "subject.agee"}]}})"}),
            "get_user: status 422: Wrong subject.agee: no such attribute");
}

TEST(FailuresTest, ListsAtMostTenFields) {
  std::string fields;
  for (int i = 0; i < 12; ++i) fields += (i == 0 ? "" : ",") + std::string(R"({"msg": "m"})");
  const HttpReply reply{422, R"({"detail": [)" + fields + "]}"};
  EXPECT_EQ(message(reply), "get_user: status 422: m; m; m; m; m; m; m; m; m; m; and 2 more");
  EXPECT_THAT(details<ValidationError>(reply).errors, SizeIs(12));
}

TEST(FailuresTest, HasTheTimeToWait) {
  EXPECT_EQ(details<RateLimitError>({429, "", std::nullopt, "7"}).retry_after,
            std::chrono::seconds(7));
  EXPECT_FALSE(details<RateLimitError>({429, "", std::nullopt, "soon"}).retry_after);
}

TEST(FailuresTest, NoPartOfAnErrorHasASecret) {
  std::string body =
      R"({"id": "K", "error_code": "K", "message": "K", "additional_info": {"K": "K"},
                         "detail": [{"loc": ["K"], "msg": "K", "type": "K"}]})";
  for (std::size_t at = body.find('K'); at != std::string::npos; at = body.find('K')) {
    body.replace(at, 1, key);
  }
  const HttpReply reply{422, body, key};
  EXPECT_THAT(message(reply), Not(HasSubstr("canary")));
  const ApiErrorDetails found = details<ValidationError>(reply);
  EXPECT_EQ(found.code, "[REDACTED]");
  EXPECT_EQ(found.request_id, "[REDACTED]");
  EXPECT_THAT(found.detail, Optional(Not(HasSubstr("canary"))));
  EXPECT_THAT(found.additional_info.dump(), Not(HasSubstr("canary")));
  EXPECT_EQ(found.errors.at(0).location, "[REDACTED]");
  EXPECT_EQ(found.errors.at(0).message, "[REDACTED]");
  EXPECT_EQ(found.errors.at(0).type, "[REDACTED]");
  EXPECT_THAT(message({302, "", key}), Not(HasSubstr("canary")));
}

TEST(FailuresTest, ARedirectIsAnUnexpectedReply) {
  try {
    fail({302, "", "req-1"}, pdp());
  } catch (const UnexpectedResponseError& error) {
    EXPECT_EQ(error.status(), 302);
    EXPECT_EQ(error.request_id(), "req-1");
    EXPECT_STREQ(error.what(),
                 "get_user: unexpected reply with status 302 from the PDP at http://localhost:7766:"
                 " it is a redirect, which the SDK does not follow. Check the PDP URL");
  }
  EXPECT_THAT(message({308}), HasSubstr("the Permit API at https://api.permit.io: it is a"));
  EXPECT_THAT(message({308}), HasSubstr("Check the API URL"));
}

TEST(FailuresTest, AHintSaysWhatToDo) {
  const std::string same_key = "Check that the PDP runs with the same API key as this client";
  EXPECT_EQ(message({401}, pdp()), "get_user: status 401. " + same_key);
  EXPECT_THAT(message({403}, pdp()), HasSubstr(same_key));
  EXPECT_EQ(message({401}, cloud_pdp()), "get_user: status 401. Check the API key");
  EXPECT_EQ(message({401}), "get_user: status 401");
  EXPECT_THAT(message({424}, pdp()), HasSubstr("did not reach the PDP within the wait"));
  EXPECT_EQ(message({424}), "get_user: status 424");
}

TEST(FailuresTest, ARefusedApprovalHasTheTextOfTheApiOnlyInItsDetails) {
  const HttpReply reply{
      400, R"({"id": "req-1", "error_code": "INVITE_REFUSED", "title": "For bea@example.com",
               "message": "It is for bea@example.com",
               "additional_info": {"errors": [{"loc": ["bea@example.com"], "msg": "Bea"}]}})"};
  EXPECT_EQ(
      message(reply, api(), approve),
      "approve_user_invite: status 400 INVITE_REFUSED (request req-1). Check that the invite is"
      " not approved already, and that the email is that of the invite");
  try {
    fail(reply, api(), approve);
  } catch (const ApiError& error) {
    EXPECT_THAT(error.details().detail, Optional(HasSubstr("It is for bea@example.com")));
  }
  // Another status of this call, and this status of another call, say what the API says.
  EXPECT_THAT(message({404, reply.body}, api(), approve), HasSubstr("bea@example.com"));
  EXPECT_THAT(message(reply), HasSubstr("bea@example.com"));
}

TEST(FailuresTest, A404OfAnUnknownPathNamesTheApiUrl) {
  const std::string hint = "If the object exists, check the API URL";
  const std::string unknown = R"({"detail":"Not Found"})";
  EXPECT_THAT(message({404, unknown}), HasSubstr("status 404: Not Found. " + hint));
  EXPECT_THAT(message({404, R"({"error_code":"NOT_FOUND"})"}), Not(HasSubstr(hint)));
  EXPECT_THAT(message({400, unknown}), Not(HasSubstr(hint)));
  EXPECT_THAT(message({404, unknown}, pdp()), Not(HasSubstr(hint)));
}

TEST(FailuresTest, SaysThatOnlyTheContainerHasTheOperation) {
  const std::string hint = "Only the PDP container has this operation, not the cloud PDP";
  for (const int status : {404, 405, 501}) {
    EXPECT_THAT(message({status, " "}, cloud_pdp(), container_route), HasSubstr(hint)) << status;
    EXPECT_THAT(message({status, " "}, cloud_pdp()), Not(HasSubstr(hint))) << status;
  }
  EXPECT_THAT(message({404, "{}"}, pdp(), container_route), Not(HasSubstr(hint)));
  // Every fact that goes through the PDP needs the container.
  Route fact = get_user;
  EXPECT_THAT(message({404}, cloud_pdp(), fact), Not(HasSubstr(hint)));
  fact.container_path = "/facts/users/{user_id}";
  EXPECT_THAT(message({404}, cloud_pdp(), fact), HasSubstr(hint));
  EXPECT_THAT(message({404}, api(), fact), Not(HasSubstr(hint)));
  EXPECT_THAT(message({500}, pdp(), container_route), Not(HasSubstr(hint)));
  EXPECT_THAT(message({404}, cloud_pdp(), all_tenants),
              AllOf(HasSubstr(hint), HasSubstr("get_user_permissions without tenants")));
  EXPECT_THAT(message({404}, cloud_pdp(), container_route), Not(HasSubstr("get_user_permissions")));
}

TEST(FailuresTest, NoReplySaysWhatToCheck) {
  const NoReply refused(NoReply::Cause::not_sent, "connection refused");
  EXPECT_EQ(message(refused, pdp()),
            "get_user: no reply from the PDP at http://localhost:7766 (connection refused). Check"
            " that the PDP is running, and that the PDP URL is right. Inside a container, localhost"
            " is that container and not its host");
  EXPECT_THAT(message(refused, pdp("http://pdp:7766")), Not(HasSubstr("Inside a container")));
  EXPECT_EQ(message(refused, cloud_pdp()),
            "get_user: no reply from the PDP at https://cloudpdp.api.permit.io (connection"
            " refused). Check that this machine can reach it");
  EXPECT_EQ(message(NoReply(NoReply::Cause::lost, "it broke"), api()),
            "get_user: no reply from the Permit API at https://api.permit.io (it broke). Check the"
            " API URL, and that this machine can reach it");
  EXPECT_THROW(fail(refused, api()), ConnectionError);
}

TEST(FailuresTest, ATimeLimitHasItsOwnType) {
  const NoReply timeout(NoReply::Cause::timeout, "x");
  EXPECT_THROW(fail(timeout, api()), TimeoutError);
  EXPECT_EQ(message(timeout, api()),
            "get_user: no complete reply from the Permit API at https://api.permit.io within 30000"
            " ms. Check the API URL, and that this machine can reach it");
}

TEST(FailuresTest, NamesTheProxyThatWantsAPassword) {
  const NoReply refused(NoReply::Cause::proxy_password, "x");
  EXPECT_THROW(fail(refused, api()), ConnectionError);
  EXPECT_EQ(message(refused, pdp("https://pdp.example.com")),
            "get_user: no reply from the PDP at https://pdp.example.com (status 407 of the proxy)."
            " Check the user name and the password in ClientOptions::proxy, or in the variable"
            " https_proxy");
}

TEST(FailuresTest, NamesTheProxyOfTheCodeIfThereIsNoReply) {
  const std::string hint =
      ". The call goes through ClientOptions::proxy, so check its host and its port too";
  Server server = api();
  server.proxy_from = ProxyFrom::code;
  EXPECT_EQ(message(NoReply(NoReply::Cause::not_sent, "connection refused"), server),
            "get_user: no reply from the Permit API at https://api.permit.io (connection refused)."
            " Check the API URL, and that this machine can reach it" +
                hint);
  EXPECT_THAT(message(NoReply(NoReply::Cause::timeout, "x"), server), HasSubstr(hint));
}

/// Returns the end of the error of a call that can go through a proxy of these variables.
std::string proxy_hint(const std::map<std::string, std::string>& variables,
                       NoReply::Cause cause = NoReply::Cause::not_sent) {
  const std::string before = "that this machine can reach it";
  Server server = api();
  server.proxy_from = ProxyFrom::environment;
  server.variables = variables;
  const std::string text = message(NoReply(cause, "x"), server);
  return text.substr(text.find(before) + before.size());
}

TEST(FailuresTest, NamesTheVariableWithTheProxyThatACallGoesThrough) {
  const std::string url = "http://user:hunter2@proxy.example.com:3128";
  const auto through = [](const std::string& name) {
    return ". The call goes through the proxy in the variable " + name + ", so check that too";
  };
  for (const std::string name : {"https_proxy", "HTTPS_PROXY", "all_proxy", "ALL_PROXY"}) {
    EXPECT_EQ(proxy_hint({{name, url}}), through(name));
    EXPECT_EQ(proxy_hint({{name, url}}, NoReply::Cause::timeout), through(name));
  }
  // libcurl takes the first of them that is not empty.
  EXPECT_EQ(proxy_hint({{"ALL_PROXY", url}, {"all_proxy", url}, {"HTTPS_PROXY", url}}),
            through("HTTPS_PROXY"));
  EXPECT_EQ(proxy_hint({{"all_proxy", url}, {"https_proxy", ""}}), through("all_proxy"));
}

TEST(FailuresTest, NamesTheVariableWithTheHostsWithoutAProxy) {
  EXPECT_EQ(proxy_hint({{"https_proxy", "http://proxy"}, {"no_proxy", ""}, {"NO_PROXY", ".test"}}),
            ". Unless NO_PROXY has this host, the call goes through the proxy in the variable "
            "https_proxy, so check that too");
  EXPECT_EQ(proxy_hint({{"https_proxy", "http://proxy"}, {"no_proxy", "*"}}), "");
}

TEST(FailuresTest, NamesNoVariableForACallThatUsesNoProxyOfTheEnvironment) {
  EXPECT_EQ(proxy_hint({}), "");
  EXPECT_EQ(proxy_hint({{"http_proxy", "http://proxy"}, {"https_proxy", ""}}), "");
  for (const ProxyFrom other : {ProxyFrom::nowhere, ProxyFrom::code}) {
    Server server = api();
    server.proxy_from = other;
    server.variables = {{"https_proxy", "http://proxy"}};
    EXPECT_THAT(message(NoReply(NoReply::Cause::not_sent, "x"), server),
                Not(HasSubstr("https_proxy")));
  }
}

TEST(FailuresTest, NamesTheClientThatWasClosed) {
  const NoReply closed(NoReply::Cause::closed, "x");
  EXPECT_THROW(fail(closed, api()), ConnectionError);
  EXPECT_EQ(message(closed, pdp()),
            "get_user: the client was closed before the PDP at http://localhost:7766 replied");
}

TEST(FailuresTest, ABodyThatIsTooLargeIsAnUnexpectedReply) {
  try {
    fail(NoReply(NoReply::Cause::too_large, "the body is larger than 64 MiB", 201), api());
  } catch (const UnexpectedResponseError& error) {
    EXPECT_EQ(error.status(), 201);
    EXPECT_STREQ(error.what(),
                 "get_user: unexpected reply with status 201 from the Permit API at"
                 " https://api.permit.io: the body is larger than 64 MiB");
  }
}

TEST(FailuresTest, AnUnexpectedReplyNamesTheProblem) {
  const Redactor redactor({key});
  const Server server = pdp();
  const Failures failures{get_user, server.endpoint, redactor, true};
  EXPECT_THAT([&] { failures.throw_unexpected(200, "req-1", "Decision.allow is missing"); },
              ThrowsMessage<UnexpectedResponseError>(
                  "get_user: unexpected reply with status 200 from the PDP at"
                  " http://localhost:7766: Decision.allow is missing"));
}

}  // namespace
}  // namespace permit::test
