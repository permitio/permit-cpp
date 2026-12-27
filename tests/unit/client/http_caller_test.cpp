#include "client/http_caller.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <permit/errors.h>
#include <permit/version.h>

#include "client/client_state.h"
#include "generated/routes.h"
#include "support/fake_transport.h"

namespace permit::test {
namespace {

namespace routes = detail::routes;
using detail::Call;
using detail::Caller;
using detail::Deadline;
using detail::Headers;
using detail::HttpReply;
using detail::HttpRequest;
using detail::NoReply;
using testing::AllOf;
using testing::Contains;
using testing::Each;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Key;
using testing::Le;
using testing::Not;
using testing::Optional;
using testing::Pair;
using testing::SizeIs;
using testing::StartsWith;
using testing::ThrowsMessage;
using namespace std::chrono_literals;

constexpr const char* scope_of_the_key =
    R"({"organization_id": "o", "project_id": "p", "environment_id": "e", "later": 1})";

/// A client on two transports without a network.
struct HttpCallerTest : testing::Test {
  HttpCallerTest() {
    options.api_key = "canary-canary-canary";
    options.api_url = "https://api.test";
    options.pdp_url = "http://pdp.test:7766";
    options.logger = [this](LogLevel, std::string_view line) { log.emplace_back(line); };
  }

  /// Makes the client again with the options of now.
  detail::ClientState& client() {
    if (state) return *state;
    auto api_transport = std::make_unique<FakeTransport>();
    auto pdp_transport = std::make_unique<FakeTransport>();
    api = api_transport.get();
    pdp = pdp_transport.get();
    detail::Settings settings =
        detail::read_settings(options, [](const char*) { return std::nullopt; });
    // Half of the longest wait, so 100 ms after the first attempt.
    state = std::make_shared<detail::ClientState>(std::move(settings), std::move(api_transport),
                                                  std::move(pdp_transport), [] { return 0.5; });
    return *state;
  }
  std::shared_ptr<const Caller> caller() { return client().caller(); }

  static std::vector<std::string> lines_of(const FakeTransport& transport) {
    std::vector<std::string> lines;
    for (const auto& sent : transport.sent()) {
      lines.push_back(sent.request.method + " " + sent.request.url);
    }
    return lines;
  }

  ClientOptions options{};
  std::vector<std::string> log{};
  FakeTransport* api = nullptr;
  FakeTransport* pdp = nullptr;
  std::shared_ptr<detail::ClientState> state{};
};

/// The same with a scope, so that nothing looks it up.
struct HttpCallerInScopeTest : HttpCallerTest {
  HttpCallerInScopeTest() { options.scope = Scope("p", "e"); }
};

Call create_user(Json body = JsonObject{{"key", "anna"}}) {
  Call call = Call::fact(routes::create_user);
  call.body = std::move(body);
  return call;
}

// ---- the request

TEST_F(HttpCallerInScopeTest, SendsTheHeadersInTheirOrder) {
  Call call = create_user();
  call.headers = {{"X-Own", "1"}};
  caller();
  api->then({201, "{}"});
  caller()->run(call);

  ASSERT_THAT(api->sent(), SizeIs(1));
  const HttpRequest request = api->sent().at(0).request;
  EXPECT_EQ(request.method, "POST");
  EXPECT_EQ(request.url, "https://api.test/v2/facts/p/e/users");
  EXPECT_THAT(request.body, Optional(std::string(R"({"key":"anna"})")));
  EXPECT_THAT(
      request.headers,
      ElementsAre(
          Pair("Authorization", "Bearer canary-canary-canary"), Pair("Accept", "application/json"),
          Pair("Content-Type", "application/json"),
          Pair("User-Agent",
               AllOf(StartsWith("permit-cpp/" + std::string(permit::version) + " (libcurl/"),
                     testing::EndsWith(")"))),
          Pair("X-Permit-Sdk-Language", "cpp"),
          Pair("X-Permit-Sdk-Version", "cpp:" + std::string(permit::version)), Pair("X-Own", "1")));
}

TEST_F(HttpCallerInScopeTest, ACallWithoutABodyHasNoContentType) {
  caller();
  api->then({200, "{}"});
  caller()->run(Call::to_api(routes::list_projects));
  EXPECT_FALSE(api->sent().at(0).request.body);
  EXPECT_THAT(api->sent().at(0).request.headers, Not(Contains(Key("Content-Type"))));
}

TEST_F(HttpCallerInScopeTest, PutsTheKeysAndTheQueryIntoTheUrl) {
  Call call = Call::fact(routes::get_user, {"a|b/c"});
  EXPECT_THAT([&] { caller()->run(call); },
              ThrowsMessage<std::invalid_argument>(StartsWith("get_user: user_id has a slash")));
  call = Call::fact(routes::get_user, {"a|b?"});
  call.query.add("search", "x y").add_flag("all", true);
  api->then({200, "{}"});
  caller()->run(call);
  EXPECT_THAT(
      lines_of(*api),
      ElementsAre("GET https://api.test/v2/facts/p/e/users/a%7Cb%3F?search=x%20y&all=true"));
}

TEST_F(HttpCallerInScopeTest, ABearerStandsInPlaceOfTheKeyForOneCall) {
  Call call = Call::in_scope(routes::list_users);
  call.bearer = Secret("token-of-the-user");
  caller();
  api->then({200, "{}"}).then({200, "{}"});
  caller()->run(call);
  caller()->run(Call::in_scope(routes::list_users));
  EXPECT_THAT(api->sent().at(0).request.headers,
              Contains(Pair("Authorization", "Bearer token-of-the-user")));
  EXPECT_THAT(api->sent().at(1).request.headers,
              Contains(Pair("Authorization", "Bearer canary-canary-canary")));

  for (const char* token : {"", " ", "hidden token", "hidden\ntoken"}) {
    call.bearer = Secret(token);
    EXPECT_THAT([&] { caller()->run(call); },
                ThrowsMessage<std::invalid_argument>(
                    "list_users: elements_token is empty or has a space or a line break"));
  }
  EXPECT_THAT(api->sent(), SizeIs(2));
}

TEST_F(HttpCallerInScopeTest, RefusesANumberThatTheApiCannotStore) {
  EXPECT_THAT([&] { caller()->run(create_user(JsonObject{{"n", 1e30}})); },
              ThrowsMessage<std::invalid_argument>(StartsWith("create_user: n is outside of")));
  Call check = Call::to_pdp(routes::check);
  check.body = JsonObject{{"n", 1e30}};
  pdp->then({200, "{}"});
  caller()->run(check);
  EXPECT_THAT(api->sent(), IsEmpty());
}

// ---- the target

TEST_F(HttpCallerInScopeTest, AnErrorNamesTheProxyThatTheCallWentThrough) {
  options.proxy = "http://proxy.test:3128";
  options.pdp_url = "http://localhost:7766";
  options.retry.max_retries = 0;
  const NoReply refused(NoReply::Cause::not_sent, "refused");
  caller();
  api->then_throw(refused);
  EXPECT_THAT([&] { caller()->run(Call::fact(routes::get_user, {"anna"})); },
              ThrowsMessage<ConnectionError>(HasSubstr("ClientOptions::proxy")));
  pdp->then_throw(refused);
  EXPECT_THAT([&] { caller()->run(Call::to_pdp(routes::check)); },
              ThrowsMessage<ConnectionError>(Not(HasSubstr("ClientOptions::proxy"))));
}

TEST_F(HttpCallerTest, ACheckGoesToThePdpWithoutAScope) {
  caller();
  pdp->then({200, "{}"});
  caller()->run(Call::to_pdp(routes::check));
  EXPECT_THAT(lines_of(*pdp), ElementsAre("POST http://pdp.test:7766/allowed"));
  EXPECT_THAT(api->sent(), IsEmpty());
}

TEST_F(HttpCallerTest, FactsGoThroughThePdpWithoutAScope) {
  options.facts_via_pdp = true;
  caller();
  pdp->then({200, "{}"}).then({201, "{}"});
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  caller()->run(create_user());
  EXPECT_THAT(lines_of(*pdp), ElementsAre("GET http://pdp.test:7766/facts/users/anna",
                                          "POST http://pdp.test:7766/facts/users"));
  EXPECT_THAT(pdp->sent().at(1).request.headers, Not(Contains(Key("X-Wait-Timeout"))));
  EXPECT_THAT(api->sent(), IsEmpty());
}

TEST_F(HttpCallerTest, ThePdpGetsOnlyKeysThatNoServerCanMisread) {
  options.facts_via_pdp = true;
  for (const char* key : {"a?b", "a#b", "a\\b", "a%2Fb", "a;"}) {
    EXPECT_THAT([&] { caller()->run(Call::fact(routes::get_user, {key})); },
                ThrowsMessage<std::invalid_argument>(StartsWith("get_user: user_id has ")))
        << key;
  }
  EXPECT_THAT(pdp->sent(), IsEmpty());
}

TEST_F(HttpCallerTest, AFactThroughThePdpIsStoredSoItsNumbersAreChecked) {
  options.facts_via_pdp = true;
  EXPECT_THAT([&] { caller()->run(create_user(JsonObject{{"n", 1e30}})); },
              ThrowsMessage<std::invalid_argument>(StartsWith("create_user: n is outside of")));
}

TEST_F(HttpCallerInScopeTest, OnlyFactsGoThroughThePdp) {
  options.facts_via_pdp = true;
  caller();
  api->then({200, "{}"}).then({200, "{}"});
  caller()->run(Call::in_scope(routes::list_role_assignments));
  caller()->run(Call::to_api(routes::get_project, {"other"}));
  EXPECT_THAT(lines_of(*api), ElementsAre("GET https://api.test/v2/facts/p/e/role_assignments",
                                          "GET https://api.test/v2/projects/other"));
}

TEST_F(HttpCallerInScopeTest, AViewWithAnotherScopeCannotUseThePdpForFacts) {
  options.facts_via_pdp = true;
  const auto view = client().with_scope(Scope("p", "e"));
  EXPECT_THAT(
      [&] { view->caller()->run(Call::fact(routes::get_user, {"anna"})); },
      ThrowsMessage<std::logic_error>(AllOf(StartsWith("get_user: "), HasSubstr("with_scope"))));
  // The limit does not go away in a view of the view.
  EXPECT_THROW(view->with_timeout(1s)->caller()->run(Call::fact(routes::get_user, {"anna"})),
               std::logic_error);

  pdp->then({200, "{}"}).then({200, "{}"});
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  view->caller()->run(Call::to_pdp(routes::check));
  api->then({200, "{}"});
  view->caller()->run(Call::in_scope(routes::list_role_assignments));
}

// ---- the wait for the PDP

TEST_F(HttpCallerTest, WaitsForThePdpAsTheClientSays) {
  options.facts_via_pdp = true;
  options.wait_for_sync = SyncWait(1500ms, SyncPolicy::fail);
  options.timeout = 5s;
  caller();
  pdp->then({201, "{}"}).then({200, "{}"}).then({200, "{}"});
  caller()->run(create_user());
  EXPECT_THAT(pdp->sent().at(0).request.headers, AllOf(Contains(Pair("X-Wait-Timeout", "1.5")),
                                                       Contains(Pair("X-Timeout-Policy", "fail"))));
  EXPECT_THAT(pdp->sent().at(0).left, AllOf(testing::Gt(5s), Le(6500ms)));

  // A call that cannot wait and a check have neither the headers nor the time.
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  caller()->run(Call::to_pdp(routes::check));
  for (const std::size_t index : {1U, 2U}) {
    EXPECT_THAT(pdp->sent().at(index).request.headers, Not(Contains(Key("X-Wait-Timeout"))));
    EXPECT_THAT(pdp->sent().at(index).left, Le(5s));
  }
}

TEST_F(HttpCallerTest, WritesTheWaitInSeconds) {
  options.facts_via_pdp = true;
  const std::vector<std::pair<std::chrono::milliseconds, std::string>> waits{
      {0ms, "0"}, {1ms, "0.001"}, {500ms, "0.5"}, {1000ms, "1"}, {1050ms, "1.05"}, {100s, "100"}};
  for (const auto& [wait, text] : waits) {
    const auto waiting = caller()->with_wait(SyncWait(wait));
    pdp->then({201, "{}"});
    waiting->run(create_user());
    EXPECT_THAT(
        pdp->sent().at(pdp->sent().size() - 1).request.headers,
        AllOf(Contains(Pair("X-Wait-Timeout", text)), Not(Contains(Key("X-Timeout-Policy")))));
  }
}

TEST_F(HttpCallerTest, ACopyThatWaitsRefusesWhatCannotWait) {
  options.facts_via_pdp = true;
  options.scope = Scope("p", "e");
  const auto waiting = caller()->with_wait(SyncWait(1s, SyncPolicy::ignore));
  EXPECT_THAT(
      [&] { waiting->run(Call::fact(routes::get_user, {"anna"})); },
      ThrowsMessage<std::logic_error>(AllOf(StartsWith("get_user: "), HasSubstr("wait_for_sync"))));
  pdp->then({201, "{}"});
  waiting->run(create_user());
  EXPECT_THAT(pdp->sent().at(pdp->sent().size() - 1).request.headers,
              Contains(Pair("X-Timeout-Policy", "ignore")));
  // It asks the API, which has nothing to wait for.
  api->then({200, "{}"});
  waiting->run(Call::in_scope(routes::list_role_assignments));
}

TEST_F(HttpCallerTest, ThePolicyOfTheClientCountsIfAWaitHasNone) {
  options.facts_via_pdp = true;
  options.wait_for_sync = SyncWait(1s, SyncPolicy::fail);
  caller();
  pdp->then({201, "{}"}).then({201, "{}"});
  caller()
      ->with_wait(SyncWait(10s, SyncPolicy::ignore))
      ->with_wait(SyncWait(2s))
      ->run(create_user());
  EXPECT_THAT(
      pdp->sent().at(pdp->sent().size() - 1).request.headers,
      AllOf(Contains(Pair("X-Wait-Timeout", "2")), Contains(Pair("X-Timeout-Policy", "fail"))));
  caller()->with_wait(SyncWait(10s, SyncPolicy::ignore))->run(create_user());
  EXPECT_THAT(pdp->sent().at(pdp->sent().size() - 1).request.headers,
              Contains(Pair("X-Timeout-Policy", "ignore")));
}

TEST_F(HttpCallerTest, AWaitNeedsThePdp) {
  EXPECT_THAT([&] { static_cast<void>(caller()->with_wait(SyncWait(1s))); },
              ThrowsMessage<std::logic_error>(HasSubstr("facts_via_pdp")));
}

TEST_F(HttpCallerTest, RefusesANegativeWait) {
  options.facts_via_pdp = true;
  EXPECT_THAT([&] { static_cast<void>(caller()->with_wait(SyncWait(-1ms))); },
              ThrowsMessage<std::invalid_argument>("wait_for_sync has a negative time"));
}

// ---- the scope

TEST_F(HttpCallerTest, LooksTheScopeUpOnce) {
  caller();
  api->then({200, scope_of_the_key}).then({200, "{}"}).then({200, "{}"}).then({200, "{}"});
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  caller()->run(Call::fact(routes::get_user, {"ben"}));
  client().with_timeout(1s)->caller()->run(Call::fact(routes::get_user, {"carl"}));
  EXPECT_THAT(lines_of(*api), ElementsAre("GET https://api.test/v2/api-key/scope",
                                          "GET https://api.test/v2/facts/p/e/users/anna",
                                          "GET https://api.test/v2/facts/p/e/users/ben",
                                          "GET https://api.test/v2/facts/p/e/users/carl"));
  EXPECT_THAT(client().scope().environment, Optional(std::string("e")));
}

TEST_F(HttpCallerTest, ChecksKeysAndBodyBeforeTheLookup) {
  EXPECT_THROW(caller()->run(Call::fact(routes::get_user, {" "})), std::invalid_argument);
  EXPECT_THROW(caller()->run(create_user(JsonObject{{"a", "\xFF"}})), std::invalid_argument);
  Call call = Call::in_scope(routes::list_users);
  call.bearer = Secret("a b");
  EXPECT_THROW(caller()->run(call), std::invalid_argument);
  EXPECT_THAT(api->sent(), IsEmpty());
}

TEST_F(HttpCallerTest, ACallWithItsOwnProjectNeedsNoScope) {
  caller();
  api->then({200, "[]"});
  caller()->run(Call::to_api(routes::list_environments, {"p"}));
  EXPECT_THAT(lines_of(*api), ElementsAre("GET https://api.test/v2/projects/p/envs"));
}

TEST_F(HttpCallerTest, AFailedLookupNamesItsOwnOperationAndIsNotKept) {
  caller();
  api->then({401, R"({"message": "no"})"});
  api->then({200, scope_of_the_key}).then({200, "{}"});
  try {
    caller()->run(Call::fact(routes::get_user, {"anna"}));
    FAIL() << "the lookup failed";
  } catch (const UnauthorizedError& error) {
    EXPECT_EQ(error.operation(), "get_api_key_scope");
  }
  caller()->run(Call::fact(routes::get_user, {"anna"}));
}

TEST_F(HttpCallerTest, ALookupIsSentAgainAsEveryRead) {
  caller();
  api->then({503}).then({200, scope_of_the_key});
  EXPECT_THAT(client().scope().project, Optional(std::string("p")));
}

TEST_F(HttpCallerTest, ALookupNeedsTheOrganization) {
  caller();
  api->then({200, "{}"}).then({200, R"({"organization_id": 1})"});
  EXPECT_THAT([&] { static_cast<void>(client().scope()); },
              ThrowsMessage<UnexpectedResponseError>(
                  AllOf(StartsWith("get_api_key_scope: "), HasSubstr("organization_id"))));
  EXPECT_THROW(static_cast<void>(client().scope()), UnexpectedResponseError);
  api->then({200, R"({"organization_id": "o", "project_id": null})"});
  EXPECT_FALSE(client().scope().project);
}

TEST_F(HttpCallerTest, AScopeThatNoCallCanUseIsNotKept) {
  caller();
  const std::vector<std::pair<std::string, std::string>> replies = {
      {R"({"organization_id": "o", "environment_id": "e"})", "project_id is missing"},
      {R"({"organization_id": "o", "project_id": null, "environment_id": "e"})",
       "project_id is missing"},
      {R"({"organization_id": "o", "project_id": "", "environment_id": "e"})",
       "project_id is blank"},
      {R"({"organization_id": "o", "project_id": "p", "environment_id": " "})",
       "environment_id is blank"},
      {R"({"organization_id": "o", "project_id": "a/b"})", "project_id has a slash"},
  };
  for (const auto& [reply, problem] : replies) {
    SCOPED_TRACE(reply);
    api->then({200, reply});
    EXPECT_THAT(
        [&] { static_cast<void>(client().scope()); },
        ThrowsMessage<UnexpectedResponseError>(AllOf(HasSubstr(problem), Not(HasSubstr("a/b")))));
  }
  api->then({200, scope_of_the_key});
  EXPECT_THAT(client().scope().project, Optional(std::string("p")));
}

TEST_F(HttpCallerTest, AKeyWithoutAnEnvironmentNeedsAScope) {
  caller();
  api->then({200, R"({"organization_id": "o", "project_id": "p"})"});
  EXPECT_THAT([&] { caller()->run(create_user()); },
              ThrowsMessage<std::logic_error>(
                  "create_user needs the environment, and neither the API key nor the client has "
                  "one. Use with_scope"));
  EXPECT_THAT(
      [&] { client().with_scope(Scope("q"))->caller()->run(create_user()); },
      ThrowsMessage<std::logic_error>(StartsWith("create_user needs the environment, and ")));
  EXPECT_THAT(api->sent(), SizeIs(1));
}

TEST_F(HttpCallerTest, AKeyOfAnOrganizationNeedsAProjectToo) {
  caller();
  api->then({200, R"({"organization_id": "o"})"});
  EXPECT_THAT([&] { caller()->run(create_user()); },
              ThrowsMessage<std::logic_error>(StartsWith("create_user needs the project, and ")));
}

TEST_F(HttpCallerTest, AViewWithAScopeAsksNobody) {
  const auto view = client().with_scope(Scope("q", "f"));
  api->then({200, "{}"});
  view->caller()->run(Call::fact(routes::get_user, {"anna"}));
  EXPECT_THAT(lines_of(*api), ElementsAre("GET https://api.test/v2/facts/q/f/users/anna"));
  EXPECT_THAT(view->scope().project, Optional(std::string("q")));
}

TEST_F(HttpCallerTest, TheLookupAndTheCallShareOneTimeLimit) {
  options.timeout = 10s;
  caller();
  api->then_do([](const HttpRequest&) -> HttpReply {
    std::this_thread::sleep_for(50ms);
    return {200, scope_of_the_key};
  });
  api->then({200, "{}"});
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  EXPECT_THAT(api->sent().at(1).left, Le(9950ms));
}

/// One thread looks the scope up within 5 s, and its lookup ends as `end` says. Another one waits
/// for it with more time, so it must ask again.
struct HttpCallerWaiterTest : HttpCallerTest {
  void expect_that_the_waiter_asks_again(const FakeTransport::Step& end) {
    options.logger = nullptr;
    const auto short_view = client().with_timeout(5s);
    std::atomic<bool> has_waiter{false};
    api->then_do([&](const HttpRequest& request) {
      while (!has_waiter) std::this_thread::sleep_for(1ms);
      // Nothing shows that a thread waits, so give it the time for it.
      std::this_thread::sleep_for(100ms);
      return end(request);
    });
    api->then({200, scope_of_the_key});

    std::thread sender([&] { EXPECT_THROW(static_cast<void>(short_view->scope()), Error); });
    while (api->sent().empty()) std::this_thread::sleep_for(1ms);
    std::thread waiter([&] {
      has_waiter = true;
      EXPECT_NO_THROW(EXPECT_THAT(client().scope().project, Optional(std::string("p"))));
    });
    sender.join();
    waiter.join();
    EXPECT_THAT(api->sent(), SizeIs(2));
  }
};

TEST_F(HttpCallerWaiterTest, DoesNotGetTheTimeLimitOfAnother) {
  expect_that_the_waiter_asks_again(
      [](const HttpRequest&) -> HttpReply { throw NoReply(NoReply::Cause::timeout, "x"); });
}

TEST_F(HttpCallerWaiterTest, DoesNotGetAFailureThatItHasTimeToRepeat) {
  expect_that_the_waiter_asks_again([](const HttpRequest&) {
    HttpReply busy{429};
    busy.retry_after = "6";
    return busy;
  });
}

// ---- the attempts

TEST_F(HttpCallerInScopeTest, SendsTheSameRequestAgain) {
  caller();
  api->then({503}).then_throw({NoReply::Cause::lost, "x"}).then({200, "{}"});
  caller()->run(Call::fact(routes::get_user, {"anna"}));
  ASSERT_THAT(api->sent(), SizeIs(3));
  EXPECT_EQ(api->sent().at(0).request.headers, api->sent().at(2).request.headers);
  EXPECT_THAT(log, ElementsAre(HasSubstr(" 503 "), HasSubstr(" lost "),
                               AllOf(HasSubstr(" 200 "), HasSubstr("attempt 3"))));
}

TEST_F(HttpCallerInScopeTest, DoesNotSendACreateTwice) {
  caller();
  api->then_throw({NoReply::Cause::lost, "x"});
  EXPECT_THROW(caller()->run(create_user()), ConnectionError);
  EXPECT_THAT(api->sent(), SizeIs(1));
}

TEST_F(HttpCallerInScopeTest, TheLastFailureIsTheResult) {
  options.retry = {1, 1ms};
  caller();
  api->then_throw({NoReply::Cause::not_sent, "x"}).then({500, R"({"message": "second"})"});
  EXPECT_THAT([&] { caller()->run(Call::fact(routes::get_user, {"anna"})); },
              ThrowsMessage<ServerError>(HasSubstr("second")));
}

TEST_F(HttpCallerInScopeTest, DoesNotWaitLongerThanTheTimeLimit) {
  options.timeout = 5s;
  caller();
  HttpReply busy{429};
  busy.retry_after = "6";
  api->then(busy);
  const auto start = Deadline::Clock::now();
  EXPECT_THROW(caller()->run(Call::fact(routes::get_user, {"anna"})), RateLimitError);
  EXPECT_LT(Deadline::Clock::now() - start, 4s);
}

TEST_F(HttpCallerInScopeTest, ARepeatedDeleteCanFindNothing) {
  const HttpReply gone{404, R"({"error_code": "NOT_FOUND"})"};
  options.retry.max_backoff = 1ms;
  caller();
  api->then_throw({NoReply::Cause::lost, "x"}).then(gone);
  caller()->run(Call::fact(routes::delete_user, {"anna"}));

  api->then({429}).then(gone);
  EXPECT_THROW(caller()->run(Call::fact(routes::delete_user, {"anna"})), NotFoundError);
}

TEST_F(HttpCallerInScopeTest, TheTimeLimitsAreThoseOfTheServer) {
  options.api_timeout = 7s;
  options.pdp_timeout = 3s;
  Call waiting = Call::to_api(routes::list_projects);
  waiting.server_wait = 20s;
  EXPECT_EQ(caller()->deadline(Call::fact(routes::get_user)).limit(), 7s);
  EXPECT_EQ(caller()->deadline(Call::to_pdp(routes::check)).limit(), 3s);
  EXPECT_EQ(caller()->deadline(waiting).limit(), 27s);
  EXPECT_EQ(client().with_timeout(1s)->caller()->deadline(waiting).limit(), 21s);
  EXPECT_EQ(client().with_timeout(1s)->caller()->deadline(Call::to_pdp(routes::check)).limit(), 1s);
}

TEST_F(HttpCallerInScopeTest, AVeryLongTimeLimitDoesNotOverflow) {
  options.timeout = std::chrono::milliseconds::max();
  Call waiting = Call::to_api(routes::list_projects);
  waiting.server_wait = std::chrono::milliseconds::max();
  EXPECT_EQ(caller()->deadline(waiting).limit(), std::chrono::hours(2 * 365 * 24));
}

TEST_F(HttpCallerTest, AFactThroughThePdpHasTheTimeOfTheApi) {
  options.facts_via_pdp = true;
  options.api_timeout = 7s;
  options.pdp_timeout = 3s;
  EXPECT_EQ(caller()->deadline(Call::fact(routes::get_user)).limit(), 7s);
  EXPECT_EQ(caller()->with_wait(SyncWait(2s))->deadline(create_user()).limit(), 9s);
}

// ---- the errors

TEST_F(HttpCallerInScopeTest, NamesTheServerThatFailed) {
  options.facts_via_pdp = true;
  caller();
  pdp->then_throw({NoReply::Cause::timeout, "x"});
  EXPECT_THAT([&] { caller()->run(Call::fact(routes::get_user, {"anna"})); },
              ThrowsMessage<TimeoutError>(HasSubstr("the PDP at http://pdp.test:7766")));
  api->then_throw({NoReply::Cause::timeout, "x"});
  EXPECT_THAT([&] { caller()->run(Call::to_api(routes::list_projects)); },
              ThrowsMessage<TimeoutError>(HasSubstr("the Permit API at https://api.test")));
}

TEST_F(HttpCallerInScopeTest, NoErrorShowsASecret) {
  options.proxy = "http://pr%6Fxyuser:pr%6Fxypassword@proxy.test";
  options.retry.max_retries = 0;
  const std::string echo =
      R"({"message": "canary-canary-canary proxyuser proxypassword token-of-the-user body-secret"})";
  Call call = Call::in_scope(routes::list_users);
  call.bearer = Secret("token-of-the-user");
  call.secrets = {Secret("body-secret")};
  caller();
  api->then({400, echo}).then_throw({NoReply::Cause::lost, echo}).then({200, "[" + echo});
  for (int i = 0; i < 3; ++i) {
    try {
      static_cast<void>(caller()->read<std::string>(call));
      FAIL() << "the reply was not good";
    } catch (const Error& error) {
      EXPECT_THAT(error.what(), AllOf(Not(HasSubstr("canary")), Not(HasSubstr("proxyuser")),
                                      Not(HasSubstr("proxypassword")), Not(HasSubstr("token-of")),
                                      Not(HasSubstr("body-secret"))));
    }
  }
  EXPECT_THAT(log, Each(Not(HasSubstr("canary"))));
}

// ---- reading replies

TEST_F(HttpCallerInScopeTest, ReadsAPageOrAPlainList) {
  caller();
  api->then({200, R"({"data": ["a"], "total_count": 7, "page_count": 2})"}).then({200, R"(["b"])"});
  const Page<std::string> page =
      caller()->list<std::string>(Call::in_scope(routes::list_users), {2, 5});
  EXPECT_THAT(page.items, ElementsAre("a"));
  EXPECT_THAT(page.total_count, Optional(7));
  EXPECT_THAT(page.page_count, Optional(2));
  EXPECT_THAT(caller()->list<std::string>(Call::in_scope(routes::list_users), {}).items,
              ElementsAre("b"));
  EXPECT_THAT(lines_of(*api),
              ElementsAre("GET https://api.test/v2/facts/p/e/users?page=2&per_page=5",
                          "GET https://api.test/v2/facts/p/e/users?page=1"));
}

TEST_F(HttpCallerInScopeTest, NamesWhatIsWrongInAReply) {
  caller();
  api->then({200, "{}"}).then({200, R"({"data": [1]})"}).then({200, ""}).then({200, "1"});
  const auto list = [&] {
    static_cast<void>(caller()->list<std::string>(Call::in_scope(routes::list_users), {}));
  };
  EXPECT_THAT(list, ThrowsMessage<UnexpectedResponseError>(HasSubstr("Page.data is missing")));
  EXPECT_THAT(list, ThrowsMessage<UnexpectedResponseError>(HasSubstr("Page.data must be a text")));
  EXPECT_THAT(list, ThrowsMessage<UnexpectedResponseError>(HasSubstr("the body is empty")));
  EXPECT_THAT([&] { static_cast<void>(caller()->read<bool>(Call::to_api(routes::list_projects))); },
              ThrowsMessage<UnexpectedResponseError>(HasSubstr("the reply must be true or false")));
}

TEST_F(HttpCallerInScopeTest, ReadsEveryPageWithTheMostItems) {
  caller();
  api->then({200, R"({"data": ["a", "b"]})"}).then({200, R"({"data": ["c"]})"});
  api->then({200, R"({"data": []})"});
  const Paged<std::string> all =
      caller()->all<std::string>(Call::in_scope(routes::list_users), {1, 1000});
  EXPECT_THAT(api->sent(), IsEmpty());
  EXPECT_THAT(std::vector<std::string>(all.begin(), all.end()), ElementsAre("a", "b", "c"));
  EXPECT_THAT(lines_of(*api),
              ElementsAre(HasSubstr("?page=1&per_page=100"), HasSubstr("?page=2&per_page=100"),
                          HasSubstr("?page=3&per_page=100")));
}

TEST_F(HttpCallerInScopeTest, EachPageHasTheWholeTimeLimit) {
  options.timeout = 500ms;
  caller();
  for (const char* const page : {R"(["a"])", R"(["b"])"}) {
    api->then_do([page](const HttpRequest&) -> HttpReply {
      std::this_thread::sleep_for(300ms);
      return {200, page};
    });
  }
  api->then({200, "[]"});
  const Paged<std::string> all = caller()->all<std::string>(Call::in_scope(routes::list_users), {});
  EXPECT_THAT(std::vector<std::string>(all.begin(), all.end()), ElementsAre("a", "b"));
  // With one limit for all pages, no time would be left.
  EXPECT_THAT(api->sent().at(2).left, testing::Gt(0ms));
}

TEST_F(HttpCallerInScopeTest, RefusesAPageBelowOne) {
  const Call call = Call::in_scope(routes::list_users);
  const auto refuses = [](const std::string& text) {
    return ThrowsMessage<std::invalid_argument>(text);
  };
  EXPECT_THAT([&] { static_cast<void>(caller()->list<Json>(call, {0})); },
              refuses("list_users: page is below 1"));
  EXPECT_THAT([&] { static_cast<void>(caller()->list<Json>(call, {1, 0})); },
              refuses("list_users: per_page is below 1"));
  EXPECT_THAT([&] { static_cast<void>(caller()->all<Json>(call, {0})); },
              refuses("list_users: page is below 1"));
  EXPECT_THAT([&] { static_cast<void>(caller()->all<Json>(call, {1, -1})); },
              refuses("list_users: per_page is below 1"));
}

// ---- close()

TEST_F(HttpCallerTest, AClosedClientSaysSoBeforeEveryOtherTest) {
  const auto old = caller();
  client().close();
  const auto closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { old->run(Call::fact(routes::get_user, {" "})); }, closed);
  EXPECT_THAT([&] { static_cast<void>(old->list<Json>(Call::fact(routes::list_users), {0})); },
              closed);
  EXPECT_THAT([&] { static_cast<void>(old->all<Json>(Call::fact(routes::list_users), {0})); },
              closed);
  EXPECT_THAT([&] { old->require_open(); }, closed);
  EXPECT_THAT([&] { static_cast<void>(old->with_wait(SyncWait(1s))); }, closed);
  EXPECT_THAT([&] { static_cast<void>(client().scope()); }, closed);
  EXPECT_THAT([&] { static_cast<void>(client().with_scope(Scope())); }, closed);
  EXPECT_THAT([&] { static_cast<void>(client().with_timeout(0ms)); }, closed);
  EXPECT_THAT(api->sent(), IsEmpty());
}

TEST_F(HttpCallerInScopeTest, ACloseBetweenTwoRequestsOfOneCallIsALostConnection) {
  const Call call = Call::to_pdp(routes::check);
  const Deadline deadline = caller()->deadline(call);
  pdp->then({200, "{}"});
  static_cast<void>(caller()->send(call, deadline));
  client().close();
  EXPECT_THROW(static_cast<void>(caller()->send_next(call, deadline)), ConnectionError);
}

TEST_F(HttpCallerInScopeTest, ACloseInALoopEndsItBeforeTheNextPage) {
  const auto open = caller();
  api->then({200, R"(["a", "b"])"});
  const Paged<std::string> all = open->all<std::string>(Call::in_scope(routes::list_users), {});
  auto item = all.begin();
  client().close();
  // The page that is here can still be read.
  ++item;
  EXPECT_EQ(*item, "b");
  const auto closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { ++item; }, closed);
  EXPECT_THAT([&] { static_cast<void>(all.begin()); }, closed);
  EXPECT_THAT(api->sent(), SizeIs(1));
}

TEST_F(HttpCallerInScopeTest, ACloseEndsTheWaitBeforeAnAttempt) {
  options.timeout = 60s;
  caller();
  HttpReply busy{429};
  busy.retry_after = "30";
  api->then_do([this, busy](const HttpRequest&) {
    client().close();
    return busy;
  });
  const auto start = Deadline::Clock::now();
  EXPECT_THAT([&] { caller()->run(Call::fact(routes::get_user, {"anna"})); },
              ThrowsMessage<ConnectionError>(HasSubstr("the client was closed")));
  EXPECT_LT(Deadline::Clock::now() - start, 20s);
}

TEST_F(HttpCallerInScopeTest, OnlyTheFirstClientClosesTheConnections) {
  const auto view = client().with_timeout(1s);
  view->close();
  EXPECT_EQ(api->wakes() + pdp->wakes(), 2);
  EXPECT_EQ(api->closes() + pdp->closes(), 0);
  api->then({200, "{}"});
  caller()->run(Call::to_api(routes::list_projects));

  const auto open = client().with_timeout(1s);
  client().close();
  EXPECT_EQ(api->wakes() + pdp->wakes(), 4);
  EXPECT_EQ(api->closes() + pdp->closes(), 2);
  EXPECT_THROW(open->caller()->require_open(), std::logic_error);
}

TEST_F(HttpCallerInScopeTest, AViewOfAViewBelongsToTheFirstClient) {
  const auto view = client().with_timeout(1s);
  const auto second = view->with_scope(Scope("q", "f"));
  view->close();
  second->caller()->require_open();
  client().close();
  EXPECT_THROW(second->caller()->require_open(), std::logic_error);
}

TEST_F(HttpCallerTest, AViewChecksItsArguments) {
  EXPECT_THAT([&] { static_cast<void>(client().with_scope(Scope())); },
              ThrowsMessage<std::invalid_argument>("with_scope: project is not set"));
  EXPECT_THAT(
      [&] { static_cast<void>(client().with_scope(Scope("p", "a/b"))); },
      ThrowsMessage<std::invalid_argument>(StartsWith("with_scope: environment has a slash")));
  EXPECT_THAT([&] { static_cast<void>(client().with_timeout(0ms)); },
              ThrowsMessage<std::invalid_argument>("with_timeout: the timeout is not positive"));
}

TEST_F(HttpCallerTest, TheLoggerGetsTheWarnings) {
  options.api_url = "http://api.test";
  client();
  EXPECT_THAT(log, ElementsAre(HasSubstr("http:")));
}

}  // namespace
}  // namespace permit::test
