#include <gmock/gmock.h>
#include <gtest/gtest-spi.h>
#include <gtest/gtest.h>
#include <chrono>
#include <thread>

#include "core/curl_transport.h"
#include "support/fake_transport.h"
#include "support/stub_server.h"

namespace permit::test {
namespace {

using namespace std::chrono_literals;
using detail::CurlTransport;
using detail::Deadline;
using detail::HttpRequest;
using detail::Lifetime;
using detail::NoReply;
using testing::ElementsAre;
using testing::Field;
using testing::SizeIs;

TEST(StubServerTest, ARequestWithoutAStepFailsTheTest) {
  EXPECT_NONFATAL_FAILURE(
      {
        const StubServer server;
        CurlTransport transport({});
        EXPECT_EQ(transport.send({"GET", server.url() + "/x", {}}, Deadline(10s), {}).status, 500);
      },
      "the stub server has no step for GET /x");
}

TEST(StubServerTest, ClosesItsConnections) {
  StubServer server;
  server.always(200);
  CurlTransport transport({});
  for (int round = 1; round < 4; ++round) {
    EXPECT_EQ(transport.send({"GET", server.url(), {}}, Deadline(10s), {}).status, 200);
    EXPECT_EQ(server.connections(), static_cast<std::size_t>(round));
    server.close_connections();
    // The system tells the client a moment after the server closed.
    std::this_thread::sleep_for(50ms);
  }
}

TEST(StubServerTest, AFailedTestShowsTheRequest) {
  Received request;
  request.line = "DELETE /v2/x";
  request.headers = {{"Authorization", "Bearer key"}};
  EXPECT_EQ(testing::PrintToString(request), "DELETE /v2/x");
  request.body = R"({"key":"a"})";
  EXPECT_EQ(testing::PrintToString(request), R"(DELETE /v2/x with {"key":"a"})");
}

TEST(FakeTransportTest, FollowsThePlan) {
  FakeTransport transport;
  transport.then({201, "made"}).then_throw(NoReply(NoReply::Cause::lost, "it broke"));
  const HttpRequest request{"POST", "http://test/x", {}};
  EXPECT_EQ(transport.send(request, Deadline(10s), {}).status, 201);
  EXPECT_THROW(static_cast<void>(transport.send(request, Deadline(5s), {})), NoReply);
  EXPECT_THAT(transport.sent(), ElementsAre(Field(&FakeTransport::Sent::left, testing::Gt(9s)),
                                            Field(&FakeTransport::Sent::left, testing::Le(5s))));
}

TEST(FakeTransportTest, SendsNothingAfterTheClose) {
  FakeTransport transport;
  Lifetime lifetime;
  lifetime.close();
  EXPECT_THROW(
      static_cast<void>(transport.send({"GET", "http://test/x", {}}, Deadline(1s), lifetime)),
      NoReply);
  EXPECT_THAT(transport.sent(), SizeIs(0));
}

TEST(FakeTransportTest, ARequestWithoutAStepFailsTheTest) {
  EXPECT_NONFATAL_FAILURE(
      {
        FakeTransport transport;
        EXPECT_THROW(
            static_cast<void>(transport.send({"GET", "http://test/x", {}}, Deadline(1s), {})),
            NoReply);
      },
      "the fake transport has no step for GET http://test/x");
}

}  // namespace
}  // namespace permit::test
