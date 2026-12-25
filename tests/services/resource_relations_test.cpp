#include <permit/services/resource_relations.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceRelationsServiceTest = ServiceTest;

TEST_F(ResourceRelationsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_relations());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
