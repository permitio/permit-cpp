#include <permit/client.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <permit/errors.h>
#include <permit/permit.h>

#include "client/client_state.h"
#include "core/deadline.h"
#include "generated/routes.h"
#include "support/service_test.h"

namespace permit::test {
namespace {

namespace routes = detail::routes;
using detail::Call;
using detail::Caller;
using detail::Deadline;
using testing::AllOf;
using testing::Each;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Optional;
using testing::SizeIs;
using testing::ThrowsMessage;
using namespace std::chrono_literals;

constexpr const char* scope_of_the_key =
    R"({"organization_id": "o", "project_id": "p", "environment_id": "e"})";

static_assert(std::is_nothrow_copy_constructible_v<Client>);
static_assert(std::is_nothrow_copy_assignable_v<Client>);

using ClientTest = ServiceTest;

/// Runs `work` in this many threads at once, and returns after the last one ended.
template <class Work>
void in_threads(std::size_t count, const Work& work) {
  std::vector<std::thread> threads;
  threads.reserve(count);
  for (std::size_t i = 0; i < count; ++i) threads.emplace_back(work);
  for (std::thread& thread : threads) thread.join();
}

TEST_F(ClientTest, ReadsTheScopeOfTheKey) {
  ClientOptions own = options(server);
  own.scope = std::nullopt;
  const Client with_key(own);
  server.then(200, scope_of_the_key);
  for (int i = 0; i < 2; ++i) {
    const Scope scope = with_key.get_scope();
    EXPECT_THAT(scope.project, Optional(std::string("p")));
    EXPECT_THAT(scope.environment, Optional(std::string("e")));
  }
  EXPECT_EQ(server.only_request().line, "GET /v2/api-key/scope");
  EXPECT_EQ(server.only_request().header("Authorization"), "Bearer permit_key_of_a_test");
}

TEST_F(ClientTest, AGivenScopeSendsNothing) {
  EXPECT_THAT(client.get_scope().environment, Optional(std::string("e")));
  EXPECT_THAT(client.with_scope(Scope("other")).get_scope().project,
              Optional(std::string("other")));
  EXPECT_THAT(client.with_timeout(1s).get_scope().project, Optional(std::string("p")));
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ClientTest, RefusesASettingWhenItIsBuilt) {
  ClientOptions own = options(server);
  own.timeout = 0ms;
  EXPECT_THAT([&] { static_cast<void>(Client(own)); },
              ThrowsMessage<std::invalid_argument>("ClientOptions::timeout is not positive"));
}

TEST_F(ClientTest, PrintsItsAddressesAndNoKey) {
  std::ostringstream out;
  out << client;
  EXPECT_EQ(out.str(), "Client{api=" + server.url() + ", pdp=" + server.url() + "}");
}

TEST_F(ClientTest, ACloseOfOneCopyClosesAll) {
  // The copy is what this test is about.
  const Client copy = client;  // NOLINT(performance-unnecessary-copy-initialization)
  copy.close();
  EXPECT_THAT([&] { static_cast<void>(client.get_scope()); },
              ThrowsMessage<std::logic_error>("the client is closed"));
  client.close();
}

TEST_F(ClientTest, ACloseOfAViewClosesNothingElse) {
  const Client view = client.with_timeout(1s);
  view.close();
  EXPECT_THROW(static_cast<void>(view.get_scope()), std::logic_error);
  EXPECT_THAT(client.get_scope().project, Optional(std::string("p")));
}

TEST_F(ClientTest, AServiceCanOutliveItsClient) {
  std::shared_ptr<const Caller> caller = detail::open_client(options(server))->caller();
  server.then(200, "{}");
  caller->run(Call::to_api(routes::list_projects));
  EXPECT_EQ(server.only_request().line, "GET /v2/projects");
}

TEST_F(ClientTest, ManyThreadsCanShareIt) {
  ClientOptions own = options(server);
  own.scope = std::nullopt;
  own.timeout = 60s;
  server.then(200, scope_of_the_key).always(200, "{}");
  const auto state = detail::open_client(own);
  std::atomic<int> good{0};
  in_threads(64, [&] {
    const std::shared_ptr<const Caller> caller = state->caller();
    for (int i = 0; i < 50; ++i) {
      caller->run(Call::fact(routes::get_user, {"anna"}));
      ++good;
    }
  });
  EXPECT_EQ(good, 64 * 50);
  // The first lookup answers all threads.
  EXPECT_THAT(server.requests(), SizeIs(64 * 50 + 1));
}

TEST_F(ClientTest, CloseEndsManyCallsAtOnce) {
  constexpr std::size_t callers = 64;
  for (std::size_t i = 0; i < callers; ++i) server.then_stall();
  ClientOptions own = options(server);
  own.timeout = 60s;
  const auto state = detail::open_client(own);
  std::thread closer([&] {
    server.wait_for_requests(callers);
    const auto start = Deadline::Clock::now();
    state->close();
    EXPECT_LT(Deadline::Clock::now() - start, 1s);
  });
  std::atomic<std::size_t> ended{0};
  const auto start = Deadline::Clock::now();
  in_threads(callers, [&] {
    try {
      state->caller()->run(Call::fact(routes::get_user, {"anna"}));
    } catch (const ConnectionError& error) {
      EXPECT_THAT(error.what(), HasSubstr("the client was closed"));
      ++ended;
    }
  });
  closer.join();
  EXPECT_EQ(ended, callers);
  EXPECT_LT(Deadline::Clock::now() - start, 30s);
}

TEST_F(ClientTest, AViewCancelsOneCall) {
  server.then_stall().then(200, "{}");
  const auto state = detail::open_client(options(server));
  const auto view = state->with_timeout(60s);
  std::thread closer([&] {
    server.wait_for_requests(1);
    view->close();
  });
  EXPECT_THROW(view->caller()->run(Call::fact(routes::get_user, {"anna"})), ConnectionError);
  closer.join();
  state->caller()->run(Call::fact(routes::get_user, {"anna"}));
}

TEST_F(ClientTest, NoTextShowsTheKey) {
  ClientOptions own = options(server);
  own.api_key = "canary-canary-canary";
  own.retry.max_retries = 0;
  std::vector<std::string> lines;
  own.logger = [&](LogLevel, std::string_view line) { lines.emplace_back(line); };
  const auto state = detail::open_client(own);
  server.then(422, R"({"error_code": "canary-canary-canary", "message": "canary-canary-canary",
                       "additional_info": {"canary-canary-canary": "canary-canary-canary"}})");
  try {
    state->caller()->run(Call::fact(routes::get_user, {"anna"}));
    FAIL() << "the status was 422";
  } catch (const ValidationError& error) {
    std::ostringstream shown;
    shown << error.what() << *error.code() << *error.details().detail
          << error.details().additional_info.dump();
    EXPECT_THAT(shown.str(), AllOf(HasSubstr("[REDACTED]"), Not(HasSubstr("canary"))));
  }
  EXPECT_THAT(lines, AllOf(SizeIs(1), Each(Not(HasSubstr("canary")))));
}

}  // namespace
}  // namespace permit::test
