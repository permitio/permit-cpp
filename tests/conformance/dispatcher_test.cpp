#include "conformance/dispatcher.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <chrono>
#include <exception>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/errors.h>
#include <permit/json.h>

#include "support/stub_server.h"

namespace permit::test {
namespace {

using nlohmann::json;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::SizeIs;
using testing::ThrowsMessage;

constexpr const char* one_user = R"({
  "key": "ann", "id": "u1", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-02T03:04:05Z", "updated_at": "2026-01-02T03:04:05Z"
})";

/// One page with two environments.
std::string two_environments() {
  json page = json::array();
  for (const char* key : {"dev", "prod"}) {
    page.push_back({{"key", key},
                    {"id", key},
                    {"name", key},
                    {"organization_id", "o"},
                    {"project_id", "p"},
                    {"created_at", "2026-01-02T03:04:05Z"},
                    {"updated_at", "2026-01-02T03:04:05Z"}});
  }
  return page.dump();
}

class DispatcherTest : public testing::Test {
 public:
  /// The settings of a client of the server, with those of `more`.
  [[nodiscard]] json options(const json& more = json::object()) const {
    json all = {{"api_key", "permit_key_of_a_test"},
                {"api_url", server.url()},
                {"pdp_url", server.url()},
                {"scope", {{"project", "p"}, {"environment", "e"}}},
                {"retry", false}};
    all.update(more);
    return all;
  }
  [[nodiscard]] json scope_of(const Handle& handle) const {
    return dispatcher.dispatch(handle, "permit.getScope", json::object());
  }

  StubServer server{};
  std::vector<std::string> log{};
  Dispatcher dispatcher{[this](LogLevel, std::string_view line) { log.emplace_back(line); }};
};

TEST_F(DispatcherTest, OpensAClientWithItsSettings) {
  const Handle handle = dispatcher.open(options({{"timeout_ms", 5000},
                                                 {"api_timeout_ms", 6000},
                                                 {"pdp_timeout_ms", 7000},
                                                 {"default_tenant", nullptr},
                                                 {"context", {{"region", "eu"}}},
                                                 {"facts_via_pdp", true},
                                                 {"wait_for_sync", {{"ms", 10}}}}));
  EXPECT_EQ(scope_of(handle), json({{"project", "p"}, {"environment", "e"}}));
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(DispatcherTest, WritesNullForAFieldThatIsNotSet) {
  const Handle handle = dispatcher.open(options({{"scope", {{"project", "q"}}}}));
  EXPECT_EQ(scope_of(handle), json({{"project", "q"}, {"environment", nullptr}}));
}

TEST_F(DispatcherTest, RefusesASettingThatItDoesNotKnow) {
  const std::vector<std::pair<json, std::string>> unknown = {
      {{{"colour", "red"}}, "colour"},
      {{{"scope", {{"project", "p"}, {"team", "t"}}}}, "team"},
      {{{"retry", {{"attempts", 1}, {"times", 2}}}}, "times"},
      {{{"retry", true}}, "retry"},
      {{{"wait_for_sync", {{"policy", "ignore"}}}}, "ms"},
      {{{"wait_for_sync", {{"ms", 1}, {"policy", "never"}}}}, "never"},
      {{{"proxy", {{"url", "http://proxy.test"}, {"port", 1}}}}, "port"},
      {{{"proxy", {{"user", "ann"}}}}, "url"}};
  for (const auto& each : unknown) {
    EXPECT_THAT([&] { static_cast<void>(dispatcher.open(options(each.first))); },
                ThrowsMessage<UsageError>(HasSubstr(each.second)));
  }
  EXPECT_THROW(static_cast<void>(dispatcher.open(json::array())), UsageError);
}

TEST_F(DispatcherTest, PassesOnWhatTheClientRefuses) {
  for (const json& more : std::vector<json>{{{"api_key", ""}},
                                            {{"timeout_ms", 0}},
                                            {{"retry", {{"attempts", 0}}}},
                                            {{"retry", {{"backoff_ms", -1}}}},
                                            {{"ca_file", "no-such-file.pem"}}}) {
    EXPECT_THROW(static_cast<void>(dispatcher.open(options(more))), std::invalid_argument) << more;
  }
}

TEST_F(DispatcherTest, CountsTheFirstRequestAsAnAttempt) {
  json without_scope = options({{"retry", {{"attempts", 2}, {"backoff_ms", 1}}}});
  without_scope.erase("scope");
  server.then(500).then(500);
  EXPECT_THROW(static_cast<void>(scope_of(dispatcher.open(without_scope))), ServerError);
  EXPECT_THAT(server.requests(), SizeIs(2));
}

TEST_F(DispatcherTest, SendsNoRequestAgainWithoutRetries) {
  json without_scope = options();
  without_scope.erase("scope");
  server.then(500);
  EXPECT_THROW(static_cast<void>(scope_of(dispatcher.open(without_scope))), ServerError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(DispatcherTest, GivesTheLogOnlyToAClientThatAsksForIt) {
  server.always(200, one_user);
  const json args = {{"path", {{"user_id", "ann"}}}};
  for (const bool wants_log : {false, true}) {
    const Handle handle = dispatcher.open(options({{"log", wants_log}}));
    static_cast<void>(dispatcher.dispatch(handle, "users.get", args));
    EXPECT_EQ(log.empty(), !wants_log);
  }
}

TEST_F(DispatcherTest, EncodesTheCredentialsOfAProxy) {
  server.then(200, one_user);
  const Handle handle = dispatcher.open(
      options({{"api_url", "http://api.test"},
               {"proxy", {{"url", server.url()}, {"user", "a:b"}, {"password", "c@d/é"}}}}));
  static_cast<void>(dispatcher.dispatch(handle, "users.get", {{"path", {{"user_id", "ann"}}}}));
  // The Base64 of `a:b:c@d/é`.
  EXPECT_EQ(server.only_request().header("Proxy-Authorization"), "Basic YTpiOmNAZC/DqQ==");
}

TEST_F(DispatcherTest, DerivesAClientWithAnotherScope) {
  const Handle handle = dispatcher.open(options());
  const Handle other = dispatcher.derive(handle, {{"scope", {{"project", "q"}}}});
  EXPECT_EQ(scope_of(other), json({{"project", "q"}, {"environment", nullptr}}));
  EXPECT_EQ(scope_of(handle), json({{"project", "p"}, {"environment", "e"}}));
}

TEST_F(DispatcherTest, DerivesAClientWithAnotherTimeLimit) {
  server.then_stall();
  const Handle handle = dispatcher.derive(dispatcher.open(options()), {{"timeout_ms", 50}});
  EXPECT_THROW(
      static_cast<void>(dispatcher.dispatch(handle, "users.get", {{"path", {{"user_id", "ann"}}}})),
      TimeoutError);
}

TEST_F(DispatcherTest, DerivesAClientThatWaits) {
  server.then(200, one_user);
  const Handle handle = dispatcher.derive(dispatcher.open(options({{"facts_via_pdp", true}})),
                                          {{"wait_for_sync", {{"ms", 1500}, {"policy", "fail"}}}});
  static_cast<void>(dispatcher.dispatch(handle, "users.create", {{"body", {{"key", "ann"}}}}));
  EXPECT_EQ(server.only_request().header("X-Wait-Timeout"), "1.5");
  EXPECT_EQ(server.only_request().header("X-Timeout-Policy"), "fail");
}

TEST_F(DispatcherTest, KeepsTheWaitInAFurtherCopy) {
  server.then(200, one_user);
  const Handle handle = dispatcher.derive(dispatcher.open(options({{"facts_via_pdp", true}})),
                                          {{"wait_for_sync", {{"ms", 1500}}}});
  const Handle again = dispatcher.derive(handle, {{"timeout_ms", 9000}});
  static_cast<void>(dispatcher.dispatch(again, "users.create", {{"body", {{"key", "ann"}}}}));
  EXPECT_EQ(server.only_request().header("X-Wait-Timeout"), "1.5");
}

TEST_F(DispatcherTest, RefusesAWaitWhenItIsDerived) {
  const json wait = {{"wait_for_sync", {{"ms", 1500}}}};
  EXPECT_THROW(static_cast<void>(dispatcher.derive(dispatcher.open(options()), wait)),
               std::logic_error);
}

TEST_F(DispatcherTest, DerivesOnlyOneChangeThatTheSdkHas) {
  const Handle handle = dispatcher.open(options());
  EXPECT_THROW(static_cast<void>(dispatcher.derive(handle, json::object())), UsageError);
  EXPECT_THROW(static_cast<void>(dispatcher.derive(handle, {{"colour", "red"}})), UsageError);
  EXPECT_THROW(static_cast<void>(
                   dispatcher.derive(handle, {{"timeout_ms", 1}, {"scope", {{"project", "q"}}}})),
               UsageError);
  EXPECT_THAT([&] { static_cast<void>(dispatcher.derive(handle, {{"facts_via_pdp", true}})); },
              ThrowsMessage<Unsupported>("typed"));
}

TEST_F(DispatcherTest, ReturnsTheResultAndWhatWasPrinted) {
  server.then(200, one_user);
  std::string printed;
  std::vector<std::string> arguments;
  const json result = dispatcher.dispatch(dispatcher.open(options()), "users.create",
                                          {{"body", {{"key", "bob"}}}}, &printed, &arguments);
  EXPECT_EQ(result.at("key"), "ann");
  EXPECT_THAT(printed, HasSubstr("ann"));
  EXPECT_THAT(arguments, ElementsAre(HasSubstr("bob")));
}

TEST_F(DispatcherTest, GivesTheArgumentsOfACallThatThrows) {
  server.then(409);
  std::vector<std::string> arguments;
  EXPECT_THROW(
      static_cast<void>(dispatcher.dispatch(dispatcher.open(options()), "users.create",
                                            {{"body", {{"key", "bob"}}}}, nullptr, &arguments)),
      ConflictError);
  EXPECT_THAT(arguments, ElementsAre(HasSubstr("bob")));
}

TEST_F(DispatcherTest, FailsForAnArgumentThatTheCallDoesNotRead) {
  server.then(200, one_user).then(404);
  const Handle handle = dispatcher.open(options());
  const json args = {{"path", {{"user_id", "ann"}}}, {"query", {{"detailed", true}}}};
  for (int i = 0; i < 2; ++i) {
    EXPECT_THAT([&] { static_cast<void>(dispatcher.dispatch(handle, "users.get", args)); },
                ThrowsMessage<UsageError>(HasSubstr("detailed")));
  }
  EXPECT_THAT(server.requests(), SizeIs(2));
}

TEST_F(DispatcherTest, RefusesAnOperationThatItDoesNotKnow) {
  const Handle handle = dispatcher.open(options());
  EXPECT_THAT([&] { static_cast<void>(dispatcher.dispatch(handle, "users.fly", json::object())); },
              ThrowsMessage<UsageError>(HasSubstr("users.fly")));
  EXPECT_THAT(
      [&] {
        static_cast<void>(
            dispatcher.iterate(handle, "permit.getScope", json::object(), std::nullopt));
      },
      ThrowsMessage<UsageError>(HasSubstr("permit.getScope")));
}

TEST_F(DispatcherTest, ReadsAnIteratorAsFarAsItIsAsked) {
  server.then(200, two_environments()).then(200, two_environments()).then(200, "[]");
  const Handle handle = dispatcher.open(options());
  const json args = {{"path", {{"proj_id", "p"}}}};
  const auto [some, some_ended] = dispatcher.iterate(handle, "environments.list", args, 1);
  EXPECT_THAT(some, SizeIs(1));
  EXPECT_FALSE(some_ended);
  const auto [every, every_ended] =
      dispatcher.iterate(handle, "environments.list", args, std::nullopt);
  EXPECT_THAT(every, SizeIs(2));
  EXPECT_TRUE(every_ended);
  EXPECT_THAT(server.requests(), SizeIs(3));
}

TEST_F(DispatcherTest, IteratesOnlyWithArgumentsThatAreRead) {
  server.then(200, two_environments());
  const json args = {{"path", {{"proj_id", "p"}, {"env_id", "e"}}}};
  EXPECT_THROW(static_cast<void>(
                   dispatcher.iterate(dispatcher.open(options()), "environments.list", args, 1)),
               UsageError);
}

/// Returns the kind of an error, for an open client and for a closed one.
std::vector<std::string> kinds_of(const std::exception& error) {
  const Dispatcher dispatcher;
  return {dispatcher.failure(error, false).at("kind").get<std::string>(),
          dispatcher.failure(error, true).at("kind").get<std::string>()};
}

template <class E>
std::vector<std::string> kinds_with_status(int status) {
  ApiErrorDetails details;
  details.status = status;
  return kinds_of(E("get_user", "it failed", details));
}

TEST(FailureTest, HasTheKindOfItsType) {
  EXPECT_THAT(kinds_with_status<UnauthorizedError>(401),
              ElementsAre("unauthorized", "unauthorized"));
  EXPECT_THAT(kinds_with_status<ForbiddenError>(403), ElementsAre("forbidden", "forbidden"));
  EXPECT_THAT(kinds_with_status<NotFoundError>(404), ElementsAre("not_found", "not_found"));
  EXPECT_THAT(kinds_with_status<ConflictError>(409), ElementsAre("conflict", "conflict"));
  EXPECT_THAT(kinds_with_status<ValidationError>(422), ElementsAre("validation", "validation"));
  EXPECT_THAT(kinds_with_status<RateLimitError>(429), ElementsAre("rate_limited", "rate_limited"));
  EXPECT_THAT(kinds_with_status<ServerError>(503), ElementsAre("server", "server"));
  EXPECT_THAT(kinds_with_status<ApiError>(418), ElementsAre("api", "api"));
  EXPECT_THAT(kinds_of(UnexpectedResponseError("get_user", "it failed", 200, std::nullopt)),
              ElementsAre("unexpected_response", "unexpected_response"));
  EXPECT_THAT(kinds_of(TimeoutError("get_user", "it failed")), ElementsAre("timeout", "timeout"));
  EXPECT_THAT(kinds_of(ConnectionError("get_user", "it failed")),
              ElementsAre("connection", "closed"));
  EXPECT_THAT(kinds_of(std::invalid_argument("it is blank")),
              ElementsAre("invalid_argument", "closed"));
  EXPECT_THAT(kinds_of(std::logic_error("it is closed")),
              ElementsAre("invalid_argument", "closed"));
}

TEST(FailureTest, IsOtherForAnErrorThatTheSdkDoesNotDocument) {
  EXPECT_THAT(kinds_of(std::out_of_range("no such item")), ElementsAre("other", "other"));
  EXPECT_THAT(kinds_of(std::runtime_error("a surprise")), ElementsAre("other", "other"));
  EXPECT_THAT(kinds_of(Error("get_user", "a surprise")), ElementsAre("other", "other"));
}

TEST(FailureTest, HasWhatTheErrorSays) {
  ApiErrorDetails details;
  details.status = 409;
  details.code = "DUPLICATE_ENTITY";
  details.request_id = "r1";
  details.additional_info = Json::parse(R"({"count": 9007199254740993})");
  const Dispatcher dispatcher;
  EXPECT_EQ(dispatcher.failure(ConflictError("create_user", "it is there", details), false),
            json({{"kind", "conflict"},
                  {"status", 409},
                  {"code", "DUPLICATE_ENTITY"},
                  {"details", {{"count", {{"$int", "9007199254740993"}}}}},
                  {"request_id", "r1"},
                  {"message", "it is there"}}));
  EXPECT_EQ(dispatcher.failure(UnexpectedResponseError("get_user", "no JSON", 200, "r2"), false),
            json({{"kind", "unexpected_response"},
                  {"status", 200},
                  {"code", nullptr},
                  {"details", nullptr},
                  {"request_id", "r2"},
                  {"message", "no JSON"}}));
  EXPECT_EQ(dispatcher.failure(std::invalid_argument("it is blank"), false),
            json({{"kind", "invalid_argument"},
                  {"status", nullptr},
                  {"code", nullptr},
                  {"details", nullptr},
                  {"request_id", nullptr},
                  {"message", "it is blank"}}));
}

}  // namespace
}  // namespace permit::test
