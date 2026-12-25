#include <permit/services/elements_configs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ElementsConfigsServiceTest = ServiceTest;

TEST_F(ElementsConfigsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.elements_configs());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
