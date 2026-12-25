#include <permit/services/user_attributes.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using UserAttributesServiceTest = ServiceTest;

TEST_F(UserAttributesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.user_attributes());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
