#include <permit/services/role_assignments.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using RoleAssignmentsServiceTest = ServiceTest;

TEST_F(RoleAssignmentsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.role_assignments());
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(RoleAssignmentsServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.role_assignments().wait_for_sync(wait)), std::logic_error);
}

}  // namespace
}  // namespace permit::test
