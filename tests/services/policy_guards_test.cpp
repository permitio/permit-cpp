#include <permit/services/policy_guards.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using PolicyGuardsServiceTest = ServiceTest;

TEST_F(PolicyGuardsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.policy_guards());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
