#include <permit/services/pdps.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using PdpsServiceTest = ServiceTest;

TEST_F(PdpsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.pdps());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
