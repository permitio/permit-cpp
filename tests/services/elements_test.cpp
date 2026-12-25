#include <permit/services/elements.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ElementsServiceTest = ServiceTest;

TEST_F(ElementsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.elements());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
