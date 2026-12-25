#include "core/curl_transport.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "support/curl_defaults.h"
#include "support/stub_server.h"

namespace permit::test {
namespace {

using namespace std::chrono_literals;
using detail::cause_of;
using detail::curl_features;
using detail::CurlFeatures;
using detail::CurlTransport;
using detail::Deadline;
using detail::HttpReply;
using detail::HttpRequest;
using detail::Lifetime;
using detail::NoReply;
using detail::ProxyFrom;
using detail::require_curl;
using detail::TransportSettings;
using std::chrono::milliseconds;
using testing::AllOf;
using testing::Contains;
using testing::Each;
using testing::ElementsAre;
using testing::Ge;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Le;
using testing::Not;
using testing::SizeIs;
using testing::StartsWith;
using testing::ThrowsMessage;
using Cause = NoReply::Cause;

/// What one attempt gave: a reply, or the cause without one.
struct Outcome {
  std::optional<HttpReply> reply{};
  std::optional<Cause> cause{};
  std::string reason{};
  milliseconds took{0};

  [[nodiscard]] int status() const { return reply.value_or(HttpReply{}).status; }
  [[nodiscard]] std::string body() const { return reply.value_or(HttpReply{}).body; }
};

Outcome attempt(CurlTransport& transport, const HttpRequest& request, milliseconds limit = 10s,
                const Lifetime& lifetime = {}) {
  Outcome outcome;
  const auto start = Deadline::Clock::now();
  try {
    outcome.reply = transport.send(request, Deadline(limit), lifetime);
  } catch (const NoReply& error) {
    outcome.cause = error.cause();
    outcome.reason = error.what();
  }
  outcome.took = std::chrono::duration_cast<milliseconds>(Deadline::Clock::now() - start);
  return outcome;
}

/// Says if one of five runs takes less than `bound`. A busy machine makes some runs slow, and a
/// mistake makes all of them slow.
testing::AssertionResult ends_within(milliseconds bound, const std::function<milliseconds()>& run) {
  milliseconds fastest = milliseconds::max();
  for (int i = 0; i < 5 && fastest >= bound; ++i) fastest = std::min(fastest, run());
  if (fastest < bound) return testing::AssertionSuccess();
  return testing::AssertionFailure() << "the fastest run took " << fastest.count() << " ms";
}

/// Runs `action` in this many threads, all at the same time, and waits for all.
void run_at_once(int threads, const std::function<void()>& action) {
  std::atomic<int> ready{0};
  std::vector<std::thread> all;
  all.reserve(static_cast<std::size_t>(threads));
  for (int i = 0; i < threads; ++i) {
    all.emplace_back([&] {
      ++ready;
      while (ready < threads) std::this_thread::yield();
      action();
    });
  }
  for (std::thread& thread : all) thread.join();
}

std::vector<std::string> header_names(const Received& request) {
  std::vector<std::string> names;
  for (const auto& [name, value] : request.headers) names.push_back(name);
  return names;
}

class CurlTransportTest : public testing::Test {
 public:
  [[nodiscard]] HttpRequest get(const std::string& path = "/") const {
    return {"GET", server.url() + path, {}};
  }
  [[nodiscard]] HttpRequest post(const std::string& path = "/") const {
    return {"POST", server.url() + path, {}, "{}"};
  }
  [[nodiscard]] Received last_request() const {
    const std::vector<Received> all = server.requests();
    return all.empty() ? Received{} : all.back();
  }

  StubServer server;
  CurlTransport transport{TransportSettings{}};
};

TEST_F(CurlTransportTest, SendsTheRequestAsItIs) {
  server.then(201, "made");
  const Outcome outcome = attempt(transport, {"POST",
                                              server.url() + "/a/%2E%2E/b?q=%20",
                                              {{"Authorization", "Bearer k"}, {"X-Empty", ""}},
                                              std::string("a\0b", 3)});
  EXPECT_EQ(outcome.status(), 201);
  EXPECT_EQ(outcome.body(), "made");
  const Received request = server.only_request();
  EXPECT_EQ(request.line, "POST /a/%2E%2E/b?q=%20");
  EXPECT_EQ(request.version, "HTTP/1.1");
  EXPECT_EQ(request.body, std::string("a\0b", 3));
  EXPECT_EQ(request.header("Authorization"), "Bearer k");
  EXPECT_EQ(request.header("Host"), server.address());
  EXPECT_THAT(header_names(request), Contains("X-Empty"));
  EXPECT_THAT(header_names(request), Not(Contains("Expect")));
}

TEST_F(CurlTransportTest, SendsALargeBodyWithoutAskingFirst) {
  server.then(200);
  const std::string body(3 << 20, 'x');
  EXPECT_EQ(attempt(transport, {"PUT", server.url() + "/", {}, body}).status(), 200);
  EXPECT_EQ(server.only_request().body, body);
  EXPECT_EQ(server.only_request().header("Expect"), "");
}

TEST_F(CurlTransportTest, NamesTheBodyOnlyIfThereIsOne) {
  for (const std::string method : {"POST", "PUT", "PATCH"}) {
    server.then(200);
    EXPECT_EQ(attempt(transport, {method, server.url() + "/", {}}).status(), 200);
    const Received request = last_request();
    EXPECT_THAT(request.line, StartsWith(method + " /"));
    EXPECT_EQ(request.header("Content-Length"), "0") << method;
    EXPECT_THAT(header_names(request), Not(Contains("Content-Type"))) << method;
  }
  for (const std::string method : {"GET", "DELETE"}) {
    server.then(200);
    EXPECT_EQ(attempt(transport, {method, server.url() + "/", {}}).status(), 200);
    EXPECT_THAT(header_names(last_request()), Each(Not(HasSubstr("Content-")))) << method;
  }
  server.then(200);
  EXPECT_EQ(attempt(transport, {"DELETE", server.url() + "/", {}, R"({"b":2})"}).status(), 200);
  EXPECT_EQ(last_request().body, R"({"b":2})");
}

TEST_F(CurlTransportTest, ARequestHasNothingOfTheOneBefore) {
  server.then(200).then(200).then(200);
  const std::string url = server.url() + "/";
  EXPECT_TRUE(
      attempt(transport, {"POST", url, {{"Authorization", "Bearer first"}, {"X-A", "1"}}, "{}"})
          .reply);
  EXPECT_TRUE(attempt(transport, {"GET", url, {{"Authorization", "Bearer second"}}}).reply);
  EXPECT_TRUE(attempt(transport, {"GET", url, {}}).reply);
  const std::vector<Received> requests = server.requests();
  ASSERT_THAT(requests, SizeIs(3));
  EXPECT_EQ(requests[1].header("Authorization"), "Bearer second");
  EXPECT_THAT(header_names(requests[1]), ElementsAre("Host", "Accept", "Authorization"));
  EXPECT_THAT(header_names(requests[2]), ElementsAre("Host", "Accept"));
  EXPECT_EQ(server.connections(), 1U);
}

TEST_F(CurlTransportTest, RefusesAHeaderThatWouldMakeAnother) {
  for (const std::string& value :
       {std::string("private-text\nX-B: 1"), std::string("private-text\r"),
        std::string("private-text\0", 13)}) {
    EXPECT_THAT(
        [&] { attempt(transport, {"GET", server.url(), {{"X-A", value}}}); },
        ThrowsMessage<std::invalid_argument>("the header X-A has a line break or a NUL byte"));
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(CurlTransportTest, TakesTheHeadersOfTheReplyInAnyCase) {
  server.then(429, "", {{"x-reQuest-iD", "r-1"}, {"RETRY-AFTER", "7"}}).then(200);
  const HttpReply first = attempt(transport, get()).reply.value_or(HttpReply{});
  EXPECT_EQ(first.status, 429);
  EXPECT_EQ(first.request_id, "r-1");
  EXPECT_EQ(first.retry_after, "7");
  const HttpReply second = attempt(transport, get()).reply.value_or(HttpReply{});
  EXPECT_EQ(second.status, 200);
  EXPECT_FALSE(second.request_id);
  EXPECT_FALSE(second.retry_after);
}

TEST_F(CurlTransportTest, TakesNoHeaderOfAnEarlyReply) {
  server.then_raw(
      "HTTP/1.1 103 Early Hints\r\nX-Request-ID: early\r\nRetry-After: 9\r\n\r\n"
      "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{}");
  const HttpReply reply = attempt(transport, get()).reply.value_or(HttpReply{});
  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(reply.body, "{}");
  EXPECT_FALSE(reply.request_id);
  EXPECT_FALSE(reply.retry_after);
}

TEST_F(CurlTransportTest, FollowsNoRedirect) {
  server.then(302, "", {{"Location", server.url() + "/other"}});
  EXPECT_EQ(attempt(transport, get()).status(), 302);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(CurlTransportTest, ABodyThatStallsEndsAtTheTimeLimit) {
  EXPECT_TRUE(ends_within(1000ms, [this] {
    server.then_raw("HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\n{");
    const Outcome outcome = attempt(transport, get(), 300ms);
    EXPECT_EQ(outcome.cause, Cause::timeout);
    return outcome.took;
  }));
}

TEST_F(CurlTransportTest, AServerThatSaysNothingEndsAtTheTimeLimit) {
  EXPECT_TRUE(ends_within(1000ms, [this] {
    server.then_stall();
    const Outcome outcome = attempt(transport, get(), 300ms);
    EXPECT_EQ(outcome.cause, Cause::timeout);
    EXPECT_GE(outcome.took, 299ms);
    return outcome.took;
  }));
}

#ifndef _WIN32
/// libcurl has the same error for a slow transfer, for a connection that the system gave up, and
/// for the end of the time limit.
TEST_F(CurlTransportTest, AConnectionThatIsGivenUpBeforeTheTimeLimitIsLost) {
  const CurlDefaults gives_up_after_a_second([](CURL* easy) {
    // NOLINTBEGIN(cppcoreguidelines-pro-type-vararg): libcurl has no other function for it.
    curl_easy_setopt(easy, CURLOPT_LOW_SPEED_LIMIT, 1000L);
    curl_easy_setopt(easy, CURLOPT_LOW_SPEED_TIME, 1L);
    // NOLINTEND(cppcoreguidelines-pro-type-vararg)
  });
  server.then_stall();
  EXPECT_EQ(attempt(transport, get(), 20s).cause, Cause::lost);
}
#endif

TEST_F(CurlTransportTest, SendsNothingWithoutTime) {
  EXPECT_EQ(attempt(transport, get(), 0ms).cause, Cause::timeout);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(CurlTransportTest, TakesALimitOfMoreThanAMonth) {
  for (const int days : {30, 365, 730}) {
    server.then(200);
    EXPECT_EQ(attempt(transport, get(), std::chrono::hours(24 * days)).status(), 200) << days;
  }
}

/// libcurl alone would send the request again, on a new connection.
TEST_F(CurlTransportTest, NeverSendsARequestTwice) {
  server.then(200).then_drop();
  EXPECT_EQ(attempt(transport, post()).status(), 200);
  const Outcome outcome = attempt(transport, post());
  EXPECT_EQ(outcome.cause, Cause::lost);
  EXPECT_THAT(server.requests(), SizeIs(2));
}

/// libcurl opens the new connection before it asks if it may send the request again.
TEST_F(CurlTransportTest, ARequestThatLeftIsLostAlsoIfNoNewConnectionComesUp) {
  server.then(200).then_leave();
  EXPECT_EQ(attempt(transport, post()).status(), 200);
  EXPECT_EQ(attempt(transport, post()).cause, Cause::lost);
  EXPECT_THAT(server.requests(), SizeIs(2));
}

TEST_F(CurlTransportTest, AfterAnIdleConnectionEndedTheNextRequestHasANewOne) {
  server.then(200).then(200);
  EXPECT_EQ(attempt(transport, post()).status(), 200);
  server.close_connections();
  // The system tells the client a moment after the server closed.
  std::this_thread::sleep_for(50ms);
  EXPECT_EQ(attempt(transport, post()).status(), 200);
  EXPECT_EQ(server.connections(), 2U);
}

TEST_F(CurlTransportTest, TellsALostRequestFromOneThatWasNotSent) {
  server.then_drop().then_cut();
  EXPECT_EQ(attempt(transport, get()).cause, Cause::lost);
  EXPECT_EQ(attempt(transport, get()).cause, Cause::lost);

  std::string closed_url;
  {
    const StubServer gone;
    closed_url = gone.url();
  }
  const Outcome outcome = attempt(transport, {"GET", closed_url, {}});
  EXPECT_EQ(outcome.cause, Cause::not_sent);
  EXPECT_THAT(outcome.reason, Not(IsEmpty()));
}

constexpr std::size_t mebibyte = std::size_t{1} << 20U;

TEST_F(CurlTransportTest, ReadsA64MebibyteBodyAndNoLargerOne) {
  server.then(200, std::string(64 * mebibyte, 'x'))
      .then(201, std::string((64 * mebibyte) + 1, 'x'));
  EXPECT_EQ(attempt(transport, get(), 60s).body().size(), 64 * mebibyte);
  try {
    static_cast<void>(transport.send(get(), Deadline(60s), {}));
    ADD_FAILURE() << "the body is too large";
  } catch (const NoReply& error) {
    EXPECT_EQ(error.cause(), Cause::too_large);
    EXPECT_EQ(error.status(), 201);
  }
}

TEST_F(CurlTransportTest, KeepsTheStatusOfAnErrorWithALongBody) {
  server.then(503, std::string(2 * mebibyte, 'x'), {{"Retry-After", "7"}}).then(200);
  const HttpReply reply = attempt(transport, get()).reply.value_or(HttpReply{});
  EXPECT_EQ(reply.status, 503);
  EXPECT_EQ(reply.body.size(), mebibyte);
  EXPECT_EQ(reply.retry_after, "7");
  // The rest of the body was not read, so the connection is no longer good.
  EXPECT_EQ(attempt(transport, get()).status(), 200);
  EXPECT_EQ(server.connections(), 2U);
}

TEST_F(CurlTransportTest, SendsNothingAfterTheClose) {
  Lifetime lifetime;
  lifetime.close();
  EXPECT_EQ(attempt(transport, get(), 10s, lifetime).cause, Cause::closed);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(CurlTransportTest, ACloseEndsEveryCallThatWaits) {
  constexpr int calls = 64;
  std::size_t requests = 0;
  const auto close_during_the_calls = [&] {
    for (int i = 0; i < calls; ++i) server.then_stall();
    requests += calls;
    Lifetime lifetime;
    std::atomic<int> closed{0};
    Deadline::Clock::time_point closed_at;
    std::thread closer([&] {
      server.wait_for_requests(requests);
      closed_at = Deadline::Clock::now();
      lifetime.close();
      transport.wake();
    });
    run_at_once(calls, [&] {
      if (attempt(transport, get(), 30s, lifetime).cause == Cause::closed) ++closed;
    });
    const auto ended_at = Deadline::Clock::now();
    closer.join();
    EXPECT_EQ(closed, calls);
    server.wait_for_open_connections(0);
    return std::chrono::duration_cast<milliseconds>(ended_at - closed_at);
  };
  // A call that nobody wakes looks only once a second if the client is closed.
  EXPECT_TRUE(ends_within(500ms, close_during_the_calls));
}

TEST_F(CurlTransportTest, NoConnectionStaysAfterTheClose) {
  constexpr int calls = 16;
  for (int round = 0; round < 20; ++round) {
    server.always(200);
    Lifetime lifetime;
    std::atomic<int> replies{0};
    std::thread closer([&] {
      while (replies < calls) std::this_thread::yield();
      lifetime.close();
      transport.wake();
      transport.close_idle();
    });
    run_at_once(calls, [&] {
      while (attempt(transport, get(), 30s, lifetime).reply) ++replies;
    });
    closer.join();
    server.wait_for_open_connections(0);
  }
  EXPECT_THAT(server.requests().size(), Ge(20U * calls));
}

TEST_F(CurlTransportTest, WakesCallsWhileOthersEnd) {
  constexpr int threads = 16;
  constexpr int calls = 50;
  // Half of the slots end after their call.
  for (int i = 0; i < threads * calls / 2; ++i) server.then(200).then_drop();
  std::atomic<bool> stops{false};
  std::thread waker([&] {
    while (!stops) transport.wake();
  });
  std::atomic<int> replies{0};
  run_at_once(threads, [&] {
    for (int i = 0; i < calls; ++i) {
      if (attempt(transport, get()).reply) ++replies;
    }
  });
  stops = true;
  waker.join();
  EXPECT_EQ(replies, threads * calls / 2);
}

TEST_F(CurlTransportTest, ClosesTheIdleConnections) {
  server.then(200).then(200);
  EXPECT_TRUE(attempt(transport, get()).reply);
  server.wait_for_open_connections(1);
  transport.close_idle();
  server.wait_for_open_connections(0);
  EXPECT_TRUE(attempt(transport, get()).reply);
}

TEST_F(CurlTransportTest, ABurstOpensNoMoreConnectionsThanCalls) {
  server.always(200);
  constexpr int calls = 100;
  std::atomic<int> failed{0};
  for (int round = 0; round < 10; ++round) {
    run_at_once(calls, [&] {
      if (!attempt(transport, post(), 30s).reply) ++failed;
    });
  }
  EXPECT_EQ(failed, 0);
  EXPECT_THAT(server.connections(), AllOf(Ge(1U), Le(std::size_t{calls})));
}

/// Sets a variable of the environment until the end of the test.
class Variable {
 public:
  Variable(std::string name, const std::string& value) : name_(std::move(name)) { set(value); }
  Variable(const Variable&) = delete;
  Variable& operator=(const Variable&) = delete;
  // NOLINTNEXTLINE(bugprone-exception-escape): it only copies pointers.
  ~Variable() { set(""); }

 private:
  void set(const std::string& value) const {
    // NOLINTBEGIN(concurrency-mt-unsafe): no other thread of the test reads a variable now.
#ifdef _WIN32
    _putenv_s(name_.c_str(), value.c_str());
#else
    if (value.empty()) {
      unsetenv(name_.c_str());
    } else {
      setenv(name_.c_str(), value.c_str(), 1);
    }
#endif
    // NOLINTEND(concurrency-mt-unsafe)
  }
  std::string name_;
};

class ProxyTest : public testing::Test {
 public:
  /// `proxy` plays the proxy, and `server` the server behind it.
  StubServer proxy;
  StubServer server;

  [[nodiscard]] TransportSettings from_code(const std::string& user = "") const {
    return {ProxyFrom::code, "http://" + user + proxy.address()};
  }
  static HttpRequest with_key(const std::string& url) {
    return {"GET", url, {{"Authorization", "Bearer secret-key"}}};
  }
};

TEST_F(ProxyTest, TheProxyOfTheCodeWinsOverTheEnvironment) {
  const Variable no_proxy("NO_PROXY", "*");
  const Variable no_proxy_in_lower_case("no_proxy", "*");
  proxy.then(200, "through the proxy");
  CurlTransport transport(from_code());
  EXPECT_EQ(attempt(transport, with_key(server.url() + "/x")).body(), "through the proxy");
  EXPECT_EQ(proxy.only_request().line, "GET " + server.url() + "/x");
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ProxyTest, WithoutAProxyTheEnvironmentDoesNotCount) {
  const Variable http("http_proxy", proxy.url());
  const Variable all("all_proxy", proxy.url());
  server.then(200, "direct");
  CurlTransport transport({ProxyFrom::nowhere});
  EXPECT_EQ(attempt(transport, with_key(server.url())).body(), "direct");
  EXPECT_THAT(proxy.requests(), IsEmpty());
}

TEST_F(ProxyTest, AProxyThatWantsAPasswordIsNamed) {
  proxy.then(407);
  CurlTransport transport(from_code());
  EXPECT_EQ(attempt(transport, with_key(server.url())).cause, Cause::proxy_password);
  EXPECT_THAT(proxy.requests(), SizeIs(1));
}

/// A libcurl without TLS refuses these URLs before it asks a proxy.
class TunnelTest : public ProxyTest {
 protected:
  void SetUp() override {
    ASSERT_TRUE(curl_features().has_tls) << "the libcurl of the tests needs TLS";
  }
};

TEST_F(TunnelTest, AProxyNeverGetsTheKey) {
  proxy.then(407);
  CurlTransport transport(from_code("user:p%40ss@"));
  EXPECT_EQ(attempt(transport, with_key("https://api.test")).cause, Cause::proxy_password);
  const Received request = proxy.only_request();
  EXPECT_EQ(request.line, "CONNECT api.test:443");
  EXPECT_EQ(request.header("Proxy-Authorization"), "Basic dXNlcjpwQHNz");
  EXPECT_EQ(request.header("Authorization"), "");
}

TEST_F(TunnelTest, AProxyThatRefusesIsNamedWithItsStatus) {
  proxy.then(403);
  CurlTransport transport(from_code());
  const Outcome outcome = attempt(transport, with_key("https://api.test"));
  EXPECT_EQ(outcome.cause, Cause::not_sent);
  EXPECT_EQ(outcome.reason, "the proxy refused with status 403");
  EXPECT_THAT(proxy.requests(), SizeIs(1));
}

TEST_F(TunnelTest, ARequestDoesNotLeaveWithoutATunnel) {
  proxy.then_drop();
  CurlTransport transport(from_code());
  EXPECT_EQ(attempt(transport, with_key("https://api.test")).cause, Cause::not_sent);
  EXPECT_THAT(proxy.requests(), SizeIs(1));
}

TEST_F(TunnelTest, TakesTheProxyOfTheEnvironment) {
  const Variable https("https_proxy", proxy.url());
  proxy.then(403);
  CurlTransport transport({ProxyFrom::environment});
  EXPECT_EQ(attempt(transport, with_key("https://api.test")).cause, Cause::not_sent);
  EXPECT_EQ(proxy.only_request().line, "CONNECT api.test:443");
}

TEST_F(TunnelTest, TheEnvironmentCanExceptAHost) {
  const Variable https("https_proxy", proxy.url());
  const Variable no_proxy("no_proxy", "127.0.0.1");
  CurlTransport transport({ProxyFrom::environment});
  // The server speaks no TLS, so the request does not arrive.
  EXPECT_FALSE(attempt(transport, with_key("https://" + server.address()), 300ms).reply);
  EXPECT_EQ(server.connections(), 1U);
  EXPECT_EQ(proxy.connections(), 0U);
}

TEST(CauseOfTest, ARequestThatLeftIsLostAndNoOther) {
  EXPECT_EQ(cause_of(false, true, 10s), Cause::lost);
  EXPECT_EQ(cause_of(false, false, 10s), Cause::not_sent);
  EXPECT_EQ(cause_of(false, true, 0ms), Cause::lost);
  EXPECT_EQ(cause_of(false, false, 0ms), Cause::not_sent);
}

/// The system can give a connection up long before the time limit of a call.
TEST(CauseOfTest, OnlyTheEndOfTheTimeIsATimeLimit) {
  EXPECT_EQ(cause_of(true, false, 0ms), Cause::timeout);
  EXPECT_EQ(cause_of(true, true, 0ms), Cause::timeout);
  EXPECT_EQ(cause_of(true, false, 20ms), Cause::timeout);
  EXPECT_EQ(cause_of(true, false, 10s), Cause::not_sent);
  EXPECT_EQ(cause_of(true, true, 10s), Cause::lost);
}

TEST(CurlFeaturesTest, KnowsTheLibcurlOfThisProcess) {
  const CurlFeatures found = curl_features();
  EXPECT_THAT(found.version, HasSubstr("."));
  EXPECT_GE(found.number, 0x075700U);
  EXPECT_NO_THROW(require_curl(found, {}));
}

TEST(CurlFeaturesTest, RefusesALibcurlThatCannotKeepThePromises) {
  const CurlFeatures good{"8.7.1", 0x080701, true, true, true};
  EXPECT_NO_THROW(require_curl(good, {true, true}));

  CurlFeatures old = good;
  old.version = "7.86.0";
  old.number = 0x075600;
  EXPECT_THAT([&] { require_curl(old, {}); },
              ThrowsMessage<std::logic_error>("this process has libcurl 7.86.0, and the SDK needs"
                                              " version 7.87.0 or later"));
  CurlFeatures blocking = good;
  blocking.looks_names_up_in_a_thread = false;
  EXPECT_THAT([&] { require_curl(blocking, {}); },
              ThrowsMessage<std::logic_error>(AllOf(HasSubstr("8.7.1"), HasSubstr("in a thread"))));
}

TEST(CurlFeaturesTest, AMissingPartOnlyMattersIfItIsNeeded) {
  const CurlFeatures plain{"8.7.1", 0x080701, true, false, false};
  EXPECT_NO_THROW(require_curl(plain, {false, false}));
  EXPECT_THAT([&] { require_curl(plain, {true, false}); },
              ThrowsMessage<std::logic_error>(HasSubstr("TLS")));
  EXPECT_THAT([&] { require_curl(plain, {false, true}); },
              ThrowsMessage<std::logic_error>(HasSubstr("proxy")));
}

}  // namespace
}  // namespace permit::test
