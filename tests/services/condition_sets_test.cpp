#include <permit/services/condition_sets.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ConditionSetsServiceTest = ServiceTest;

TEST_F(ConditionSetsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.condition_sets());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
