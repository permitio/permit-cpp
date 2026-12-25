#include <permit/services/access_requests.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using AccessRequestsServiceTest = ServiceTest;

TEST_F(AccessRequestsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.access_requests());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
