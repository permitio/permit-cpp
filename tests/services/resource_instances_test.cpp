#include <permit/services/resource_instances.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ResourceInstancesServiceTest = ServiceTest;

TEST_F(ResourceInstancesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.resource_instances());
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceInstancesServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.resource_instances().wait_for_sync(wait)),
               std::logic_error);
}

}  // namespace
}  // namespace permit::test
