#include "core/retries.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::Call;
using detail::failure_of;
using detail::is_deleted_before;
using detail::is_unclear;
using detail::NoReply;
using detail::parse_retry_after;
using detail::Resend;
using detail::Retries;
using detail::Route;
using std::chrono::milliseconds;
using testing::AllOf;
using testing::Gt;
using testing::Le;
using testing::Optional;
using namespace std::chrono_literals;

/// Always waits as long as it can.
Retries longest_waits(RetryPolicy policy = {}) {
  return {policy, [] { return 0.9999999; }};
}

/// Returns the failure of a cause that does not end the call.
Retries::Failure failure_after(NoReply::Cause cause) {
  constexpr Retries::Failure no_failure{-1};
  return failure_of(cause).value_or(no_failure);
}

bool is_sent_again(Resend resend, const Retries::Failure& failure, bool unclear = false) {
  return longest_waits().next(resend, 1, failure, unclear).has_value();
}

TEST(RetriesTest, SendsAgainAfterTheStatusesOfItsRule) {
  const std::vector<int> passing{429, 500, 502, 503, 504};
  for (int status = 300; status < 600; ++status) {
    const Retries::Failure failure{status};
    const bool passes = std::find(passing.begin(), passing.end(), status) != passing.end();
    EXPECT_FALSE(is_sent_again(Resend::never, failure)) << status;
    EXPECT_EQ(is_sent_again(Resend::if_refused, failure), status == 429) << status;
    EXPECT_EQ(is_sent_again(Resend::if_failed, failure), passes) << status;
    EXPECT_EQ(is_sent_again(Resend::if_failed_or_conflict, failure), passes || status == 409)
        << status;
  }
}

TEST(RetriesTest, SendsAgainAfterAConflictThatItCanHaveMade) {
  const Retries::Failure conflict{409};
  EXPECT_TRUE(is_sent_again(Resend::if_failed, conflict, true));
  EXPECT_FALSE(is_sent_again(Resend::if_failed, conflict, false));
  EXPECT_FALSE(is_sent_again(Resend::if_refused, conflict, true));
  EXPECT_FALSE(is_sent_again(Resend::never, conflict, true));
}

TEST(RetriesTest, SendsAgainAfterAConnectionThatFailed) {
  for (const auto cause : {NoReply::Cause::not_sent, NoReply::Cause::lost}) {
    const Retries::Failure failure = failure_after(cause);
    EXPECT_FALSE(is_sent_again(Resend::never, failure));
    EXPECT_FALSE(is_sent_again(Resend::if_refused, failure));
    EXPECT_TRUE(is_sent_again(Resend::if_failed, failure));
    EXPECT_TRUE(is_sent_again(Resend::if_failed_or_conflict, failure));
  }
}

TEST(RetriesTest, NothingIsSentAfterAnEndOfTheCall) {
  EXPECT_FALSE(failure_of(NoReply::Cause::timeout));
  EXPECT_FALSE(failure_of(NoReply::Cause::closed));
  EXPECT_FALSE(failure_of(NoReply::Cause::proxy_password));
  EXPECT_FALSE(failure_of(NoReply::Cause::too_large));
}

TEST(RetriesTest, KnowsWhenTheServerMayHaveDoneTheWork) {
  EXPECT_TRUE(is_unclear(failure_after(NoReply::Cause::lost)));
  EXPECT_FALSE(is_unclear(failure_after(NoReply::Cause::not_sent)));
  EXPECT_TRUE(is_unclear({500}));
  EXPECT_TRUE(is_unclear({504}));
  EXPECT_FALSE(is_unclear({429}));
  EXPECT_FALSE(is_unclear({409}));
}

TEST(RetriesTest, StopsAfterTheLastRetry) {
  RetryPolicy policy;
  policy.max_retries = 2;
  const Retries retries = longest_waits(policy);
  EXPECT_TRUE(retries.next(Resend::if_failed, 1, {503}, false));
  EXPECT_TRUE(retries.next(Resend::if_failed, 2, {503}, false));
  EXPECT_FALSE(retries.next(Resend::if_failed, 3, {503}, false));
  policy.max_retries = 0;
  EXPECT_FALSE(longest_waits(policy).next(Resend::if_failed, 1, {503}, false));
}

TEST(RetriesTest, TheLongestWaitDoublesUpToTheLimitOfThePolicy) {
  RetryPolicy policy;
  policy.max_retries = 100;
  const Retries retries = longest_waits(policy);
  const std::vector<milliseconds> expected{200ms, 400ms, 800ms, 1600ms, 3200ms, 5000ms, 5000ms};
  int attempt = 0;
  for (const milliseconds wait : expected) {
    ++attempt;
    EXPECT_EQ(retries.next(Resend::if_failed, attempt, {503}, false), wait) << attempt;
  }
  EXPECT_EQ(retries.next(Resend::if_failed, 100, {503}, false), 5000ms);
}

TEST(RetriesTest, DoublesAtMostTwentyTimes) {
  RetryPolicy policy;
  policy.max_retries = 1000;
  policy.max_backoff = std::chrono::hours(1000);
  const Retries retries = longest_waits(policy);
  const milliseconds most = 200ms * 1'048'576;
  for (const int attempt : {21, 22, 64, 65, 1000}) {
    EXPECT_THAT(retries.next(Resend::if_failed, attempt, {503}, false),
                Optional(AllOf(Le(most), Gt(most - 1min))));
  }
}

TEST(RetriesTest, TheWaitIsRandomFromZero) {
  double random = 0;
  const Retries retries({}, [&] { return random; });
  EXPECT_EQ(retries.next(Resend::if_failed, 1, {503}, false), 0ms);
  random = 0.5;
  EXPECT_EQ(retries.next(Resend::if_failed, 1, {503}, false), 100ms);
}

TEST(RetriesTest, WaitsAsLongAsTheServerAsks) {
  const Retries retries = longest_waits();
  EXPECT_EQ(retries.next(Resend::if_refused, 1, {429, false, 0ms}, false), 0ms);
  EXPECT_EQ(retries.next(Resend::if_refused, 1, {429, false, 7s}, false), 7s);
  EXPECT_EQ(retries.next(Resend::if_failed, 1, {503, false, 60s}, false), 60s);
  EXPECT_EQ(retries.next(Resend::if_failed, 1, {503, false, 60001ms}, false), std::nullopt);
  EXPECT_EQ(retries.next(Resend::if_failed, 1, {400, false, 1s}, false), std::nullopt);
}

TEST(RetryAfterTest, ReadsSecondsAndDates) {
  const auto now = std::chrono::system_clock::from_time_t(1'798'020'000);  // 2026-12-23T10:00:00Z
  EXPECT_EQ(parse_retry_after("0", now), 0ms);
  EXPECT_EQ(parse_retry_after("120", now), 120s);
  EXPECT_EQ(parse_retry_after("007", now), 7s);
  EXPECT_EQ(parse_retry_after("Wed, 23 Dec 2026 10:00:07 GMT", now), 7s);
  EXPECT_EQ(parse_retry_after("Fri, 01 Jan 2027 10:00:00 GMT", now), std::chrono::hours(9 * 24));
  EXPECT_EQ(parse_retry_after("Wed, 23 Dec 2026 10:00:01 GMT", now + 300ms), 700ms);
  EXPECT_EQ(parse_retry_after("Wed, 23 Dec 2026 09:59:59 GMT", now), 0ms);
  EXPECT_EQ(parse_retry_after("Thu, 01 Jan 1970 00:00:00 GMT", now), 0ms);
}

TEST(RetryAfterTest, AHugeNumberDoesNotOverflow) {
  EXPECT_THAT(parse_retry_after("9223372036854775807", {}),
              Optional(Gt(std::chrono::hours(1'000'000))));
}

/// The clock of some systems counts nanoseconds, and these dates do not fit into 64 bits of them.
TEST(RetryAfterTest, ADateFarAwayDoesNotOverflow) {
  const auto now = std::chrono::system_clock::from_time_t(1'798'020'000);
  EXPECT_THAT(parse_retry_after("Fri, 31 Dec 9999 23:59:59 GMT", now),
              Optional(Gt(std::chrono::hours(24 * 365 * 7000))));
  EXPECT_EQ(parse_retry_after("Mon, 01 Jan 0001 00:00:00 GMT", now), 0ms);
}

TEST(RetryAfterTest, IgnoresAnythingElse) {
  for (const char* text : {"",
                           " ",
                           "-1",
                           "+1",
                           "1.5",
                           "1e3",
                           "0x10",
                           "soon",
                           "7 s",
                           "99999999999999999999",
                           "Wed, 23 Dec 2026 10:00:07",
                           "Wed, 23 Dec 2026 10:00:07 UTC",
                           "Xyz, 23 Dec 2026 10:00:07 GMT",
                           "Wed, 23 Xyz 2026 10:00:07 GMT",
                           "Wed, 32 Dec 2026 10:00:07 GMT",
                           "Wed, 23 Dec 2026 25:00:07 GMT",
                           "Wed, 23 Dec 2026 10:00:0a GMT",
                           "Wed, 23-Dec-2026 10:00:07 GMT",
                           "Wed. 23 Dec 2026 10:00:07 GMT",
                           "2026-12-23T10:00:07Z"}) {
    EXPECT_EQ(parse_retry_after(text, {}), std::nullopt) << text;
  }
}

constexpr Route remove_route{"delete_user", "DELETE", "/v2/users/{user_id}", "", Resend::if_failed,
                             false,         false};

TEST(DeletedBeforeTest, A404AfterAnUnclearFailureIsSuccess) {
  const Call call = Call::to_api(remove_route, {"ann"});
  const detail::HttpReply not_found{404, R"({"error_code": "NOT_FOUND", "message": "m"})"};
  const detail::HttpReply no_user{404, R"({"detail": "No such user found under tenant acme"})"};
  EXPECT_TRUE(is_deleted_before(call, not_found, true));
  EXPECT_TRUE(is_deleted_before(call, no_user, true));
  EXPECT_FALSE(is_deleted_before(call, not_found, false));
  EXPECT_FALSE(is_deleted_before(call, no_user, false));

  const detail::HttpReply unreadable_info{
      404, R"({"error_code": "NOT_FOUND", "additional_info": {"a": 1, "a": 2}})"};
  EXPECT_TRUE(is_deleted_before(call, unreadable_info, true));
}

TEST(DeletedBeforeTest, EveryOther404IsAnError) {
  const Call call = Call::to_api(remove_route, {"ann"});
  for (const char* body :
       {"", "{}", R"({"detail": "Not Found"})", R"({"error_code": "OTHER"})",
        R"({"error_code": "OTHER", "message": "No such user found under tenant acme"})",
        R"({"message": "Hm. No such user found under tenant acme"})", "<html></html>"}) {
    EXPECT_FALSE(is_deleted_before(call, {404, body}, true)) << body;
  }
  const std::string gone = R"({"error_code": "NOT_FOUND"})";
  EXPECT_FALSE(is_deleted_before(call, {410, gone}, true));

  Route get = remove_route;
  get.method = "GET";
  EXPECT_FALSE(is_deleted_before(Call::to_api(get, {"ann"}), {404, gone}, true));

  Call with_body = call;
  with_body.body = JsonArray{"ann"};
  EXPECT_FALSE(is_deleted_before(with_body, {404, gone}, true));
}

}  // namespace
}  // namespace permit::test
