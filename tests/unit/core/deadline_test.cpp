#include "core/deadline.h"

#include <gtest/gtest.h>
#include <chrono>
#include <thread>

namespace permit::test {
namespace {

using detail::Deadline;
using namespace std::chrono_literals;

TEST(DeadlineTest, KnowsItsLimitAndTheTimeThatIsLeft) {
  const Deadline deadline(10s);
  EXPECT_EQ(deadline.limit(), 10s);
  EXPECT_GT(deadline.left(), 9s);
  EXPECT_LE(deadline.left(), 10s);
  EXPECT_FALSE(deadline.passed());
}

TEST(DeadlineTest, TheTimeThatIsLeftIsRoundedUp) {
  for (int i = 0; i < 20; ++i) {
    const Deadline deadline(2ms);
    while (deadline.left() > 0ms) {
    }
    EXPECT_TRUE(deadline.passed()) << "some time was left";
  }
}

TEST(DeadlineTest, NothingIsLeftAfterTheEnd) {
  const Deadline deadline(1ms);
  std::this_thread::sleep_for(5ms);
  EXPECT_EQ(deadline.left(), 0ms);
  EXPECT_TRUE(deadline.passed());
}

TEST(DeadlineTest, ALimitOfAYearAndAWaitOfAYearStayWhole) {
  constexpr std::chrono::hours year(365 * 24);
  EXPECT_EQ(Deadline(year + year).limit(), year + year);
}

TEST(DeadlineTest, TheLongestLimitDoesNotOverflow) {
  const Deadline deadline(std::chrono::milliseconds::max());
  EXPECT_GT(deadline.left(), std::chrono::hours(700 * 24));
  EXPECT_FALSE(deadline.passed());
}

}  // namespace
}  // namespace permit::test
