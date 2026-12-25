#include <permit/services/resource_actions.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceActionsServiceTest = ServiceTest;

TEST_F(ResourceActionsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_actions());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
