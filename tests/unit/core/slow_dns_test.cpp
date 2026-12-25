#include <curl/curl.h>
#include <gtest/gtest.h>
#include <chrono>
#include <optional>
#include <thread>

#include "core/curl_transport.h"

namespace permit::test {
namespace {

using namespace std::chrono_literals;
using detail::CurlTransport;
using detail::Deadline;
using detail::Lifetime;
using detail::NoReply;

/// The lookup of slow.test takes 3 s, so a call that ends before did not wait for it.
constexpr auto before_the_lookup_ends = 2s;

/// Returns why a request to slow.test failed. The test runs with the library of
/// support/slow_dns.cpp.
std::optional<NoReply::Cause> call_slow_host(CurlTransport& transport,
                                             std::chrono::milliseconds limit,
                                             const Lifetime& lifetime) {
  try {
    static_cast<void>(transport.send({"GET", "http://slow.test/", {}}, Deadline(limit), lifetime));
  } catch (const NoReply& error) {
    return error.cause();
  }
  return std::nullopt;
}

class SlowDnsTest : public testing::Test {
 protected:
  void SetUp() override {
    if (curl_version_info(CURLVERSION_NOW)->ares != nullptr) {
      GTEST_SKIP() << "this libcurl looks names up with c-ares, which never calls getaddrinfo";
    }
  }
};

TEST_F(SlowDnsTest, ANameLookupEndsAtTheTimeLimit) {
  CurlTransport transport({});
  const auto start = Deadline::Clock::now();
  EXPECT_EQ(call_slow_host(transport, 300ms, {}), NoReply::Cause::timeout);
  EXPECT_LT(Deadline::Clock::now() - start, before_the_lookup_ends);
}

TEST_F(SlowDnsTest, ACloseEndsANameLookup) {
  CurlTransport transport({});
  Lifetime lifetime;
  const auto start = Deadline::Clock::now();
  std::thread closer([&] {
    std::this_thread::sleep_for(200ms);
    lifetime.close();
    transport.wake();
  });
  EXPECT_EQ(call_slow_host(transport, 10s, lifetime), NoReply::Cause::closed);
  EXPECT_LT(Deadline::Clock::now() - start, before_the_lookup_ends);
  closer.join();
}

}  // namespace
}  // namespace permit::test
