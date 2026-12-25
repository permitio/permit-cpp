#include <permit/services/projects.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::IsEmpty;

using ProjectsServiceTest = ServiceTest;

TEST_F(ProjectsServiceTest, ComesFromTheClientWithoutARequest) {
  static_cast<void>(client.projects());
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
