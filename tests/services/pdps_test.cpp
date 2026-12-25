#include <permit/services/pdps.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::Each;
using testing::ElementsAre;
using testing::Field;
using testing::SizeIs;

using PdpsServiceTest = ServiceTest;

// A second refresh only makes the PDPs read the same data again.
TEST_F(PdpsServiceTest, SendsARefreshAgainAfterALostReply) {
  constexpr const char* refresh_json = R"({"update_id": "u1", "pdp_ids": ["c1"]})";
  PdpDataRefreshRequest request;
  request.reason = "The staff list changed";
  server.then_drop().then(200, refresh_json).then_drop().then(200, refresh_json);
  EXPECT_THAT(client.pdps().refresh(request).pdp_ids, ElementsAre("c1"));
  EXPECT_EQ(client.pdps().refresh_pdp("c1", request).update_id, "u1");
  EXPECT_THAT(server.requests(), SizeIs(4));
  EXPECT_THAT(server.requests(),
              Each(Field(&Received::body, R"({"reason":"The staff list changed"})")));
}

}  // namespace
}  // namespace permit::test
