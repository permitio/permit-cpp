#include <permit/services/resource_roles.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceRolesServiceTest = ServiceTest;

TEST_F(ResourceRolesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_roles());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
