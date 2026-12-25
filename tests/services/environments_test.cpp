#include <permit/services/environments.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using EnvironmentsServiceTest = ServiceTest;

TEST_F(EnvironmentsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.environments());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
