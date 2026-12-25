#include <permit/services/relationship_tuples.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using RelationshipTuplesServiceTest = ServiceTest;

TEST_F(RelationshipTuplesServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.relationship_tuples());
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(RelationshipTuplesServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.relationship_tuples().wait_for_sync(wait)),
               std::logic_error);
}

}  // namespace
}  // namespace permit::test
