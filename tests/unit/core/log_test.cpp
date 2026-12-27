#include "core/log.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace permit::test {
namespace {

using detail::Log;
using detail::NoReply;
using detail::Resend;
using detail::Route;
using testing::ElementsAre;
using testing::Pair;

constexpr Route create_user{"create_user",  "POST",        "/v2/facts/{proj_id}/{env_id}/users",
                            "/facts/users", Resend::never, true,
                            false};

class LogTest : public testing::Test {
 protected:
  std::vector<std::pair<LogLevel, std::string>> lines;
  Log log{[this](LogLevel level, std::string_view line) { lines.emplace_back(level, line); }};
};

TEST_F(LogTest, HasOneLineForEachAttempt) {
  log.reply({create_user, false, 1, std::chrono::milliseconds(34)}, 201);
  log.no_reply({create_user, true, 2, std::chrono::milliseconds(0)}, NoReply::Cause::timeout);
  EXPECT_THAT(
      lines,
      ElementsAre(Pair(LogLevel::debug,
                       "create_user POST /v2/facts/{proj_id}/{env_id}/users 201 34 ms attempt 1"),
                  Pair(LogLevel::debug, "create_user POST /facts/users timeout 0 ms attempt 2")));
}

TEST_F(LogTest, NamesEachCause) {
  using Cause = NoReply::Cause;
  const std::vector<std::pair<Cause, std::string>> names{
      {Cause::not_sent, "not_sent"}, {Cause::proxy_password, "proxy_password"},
      {Cause::lost, "lost"},         {Cause::timeout, "timeout"},
      {Cause::closed, "closed"},     {Cause::too_large, "too_large"}};
  Route check = create_user;
  check.container_path = "";
  for (const auto& [cause, name] : names) {
    lines.clear();
    log.no_reply({check, true, 1, std::chrono::milliseconds(5)}, cause);
    EXPECT_THAT(lines, ElementsAre(Pair(LogLevel::debug,
                                        "create_user POST /v2/facts/{proj_id}/{env_id}/users " +
                                            name + " 5 ms attempt 1")));
  }
}

TEST_F(LogTest, WritesAWarning) {
  log.warning("the API URL is not https");
  EXPECT_THAT(lines, ElementsAre(Pair(LogLevel::warning, "the API URL is not https")));
}

TEST(LogWithoutLoggerTest, WritesNothing) {
  const Log log(nullptr);
  log.reply({create_user, false, 1, std::chrono::milliseconds(1)}, 200);
  log.no_reply({create_user, false, 1, std::chrono::milliseconds(1)}, NoReply::Cause::lost);
  log.warning("x");
}

TEST(LogWithoutLoggerTest, IgnoresAnExceptionOfTheLogger) {
  const Log log([](LogLevel, std::string_view) { throw std::runtime_error("x"); });
  EXPECT_NO_THROW(log.reply({create_user, false, 1, std::chrono::milliseconds(1)}, 200));
  EXPECT_NO_THROW(log.warning("x"));
}

}  // namespace
}  // namespace permit::test
