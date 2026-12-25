#include <permit/services/api_keys.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ApiKeysServiceTest = ServiceTest;

TEST_F(ApiKeysServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.api_keys());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
