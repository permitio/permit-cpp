#include <permit/services/groups.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using GroupsServiceTest = ServiceTest;

TEST_F(GroupsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.groups());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
