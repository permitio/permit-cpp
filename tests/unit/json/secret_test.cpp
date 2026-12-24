#include <permit/secret.h>

#include <gtest/gtest.h>
#include <ostream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace permit::test {
namespace {

template <class T, class = void>
constexpr bool can_be_printed = false;
template <class T>
constexpr bool
    can_be_printed<T, std::void_t<decltype(std::declval<std::ostream&>() << std::declval<T>())>> =
        true;

TEST(SecretTest, GivesItsTextOnlyWhenAsked) {
  EXPECT_EQ(Secret("s3cret").reveal(), "s3cret");
  static_assert(can_be_printed<std::string>);
  static_assert(!can_be_printed<Secret>);
  static_assert(!std::is_convertible_v<Secret, std::string>);
  static_assert(!std::is_convertible_v<Secret, std::string_view>);
  static_assert(!std::is_convertible_v<std::string, Secret>);
}

TEST(SecretTest, ComparesTheText) {
  EXPECT_TRUE(Secret("a") == Secret("a"));
  EXPECT_TRUE(Secret("a") != Secret("b"));
}

}  // namespace
}  // namespace permit::test
