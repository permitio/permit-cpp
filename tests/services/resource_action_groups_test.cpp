#include <permit/services/resource_action_groups.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceActionGroupsServiceTest = ServiceTest;

TEST_F(ResourceActionGroupsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_action_groups());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
