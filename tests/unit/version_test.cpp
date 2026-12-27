#include <gtest/gtest.h>
#include <permit/version.h>

namespace permit::test {
namespace {

TEST(VersionTest, TheBuildReadsTheVersionOfTheHeader) { EXPECT_EQ(version, PROJECT_VERSION); }

}  // namespace
}  // namespace permit::test
