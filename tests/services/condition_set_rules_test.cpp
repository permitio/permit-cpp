#include <permit/services/condition_set_rules.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ConditionSetRulesServiceTest = ServiceTest;

TEST_F(ConditionSetRulesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.condition_set_rules());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
