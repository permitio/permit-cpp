#include <permit/services/resource_attributes.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceAttributesServiceTest = ServiceTest;

TEST_F(ResourceAttributesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_attributes());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
