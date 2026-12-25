#include <permit/services/roles.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using RolesServiceTest = ServiceTest;

TEST_F(RolesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.roles());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
