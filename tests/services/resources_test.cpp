#include <permit/services/resources.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourcesServiceTest = ServiceTest;

TEST_F(ResourcesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resources());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
