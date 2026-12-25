#include <permit/services/audit_logs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using AuditLogsServiceTest = ServiceTest;

TEST_F(AuditLogsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.audit_logs());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
