#include "core/environment.h"

#include <gtest/gtest.h>

namespace permit::test {
namespace {

using detail::read_variable;

TEST(EnvironmentTest, ReadsTheVariablesOfTheProcess) {
  EXPECT_FALSE(read_variable("PERMIT_NO_SUCH_VARIABLE_FOR_SURE"));
  EXPECT_TRUE(read_variable("PATH"));
}

}  // namespace
}  // namespace permit::test
