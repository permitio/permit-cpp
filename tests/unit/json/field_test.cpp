#include <permit/field.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <permit/json.h>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::IsEmpty;
using testing::Optional;

TEST(FieldTest, StartsAsNotSet) {
  const Field<std::string> field;
  EXPECT_FALSE(field.is_set());
  EXPECT_FALSE(field.is_null());
  EXPECT_EQ(field.value(), std::nullopt);
}

TEST(FieldTest, AValueIsSet) {
  Field<std::string> text;
  text = "a";
  EXPECT_TRUE(text.is_set());
  EXPECT_FALSE(text.is_null());
  EXPECT_EQ(text.value(), "a");
  text = "";
  EXPECT_TRUE(text.is_set());
  EXPECT_EQ(text.value(), "");
}

TEST(FieldTest, NullIsSetAndHasNoValue) {
  ClearableField<std::string> field;
  field = "a";
  field = nullptr;
  EXPECT_TRUE(field.is_set());
  EXPECT_TRUE(field.is_null());
  EXPECT_EQ(field.value(), std::nullopt);
}

TEST(FieldTest, ResetMakesAValueNotSet) {
  ClearableField<std::string> field;
  field = "a";
  field.reset();
  EXPECT_FALSE(field.is_set());
  EXPECT_EQ(field.value(), std::nullopt);
}

TEST(FieldTest, ResetMakesNullNotSet) {
  ClearableField<std::string> field;
  field = nullptr;
  field.reset();
  EXPECT_FALSE(field.is_set());
  EXPECT_FALSE(field.is_null());
}

TEST(FieldTest, TakesAListOrAnObjectInBraces) {
  Field<std::vector<std::string>> list;
  list = {"a", "b"};
  EXPECT_THAT(list.value(), Optional(ElementsAre("a", "b")));
  list = std::vector<std::string>{};
  EXPECT_THAT(list.value(), Optional(IsEmpty()));
  Field<JsonObject> object;
  object = {{"department", "sales"}, {"level", 3}};
  EXPECT_THAT(object.value(), Optional(JsonObject{{"level", 3}, {"department", "sales"}}));
}

TEST(FieldTest, AnIntegerFieldTakesEveryInteger) {
  Field<std::int64_t> count;
  count = 3;
  EXPECT_EQ(count.value(), 3);
  count = std::size_t{4};
  EXPECT_EQ(count.value(), 4);
  count = std::uint8_t{5};
  EXPECT_EQ(count.value(), 5);
  count = std::uint64_t{9223372036854775807U};
  EXPECT_EQ(count.value(), std::numeric_limits<std::int64_t>::max());
}

TEST(FieldTest, AnIntegerThatDoesNotFitThrowsAndChangesNothing) {
  Field<std::int64_t> count;
  count = 3;
  EXPECT_THROW(count = std::uint64_t{9223372036854775808U}, std::invalid_argument);
  EXPECT_EQ(count.value(), 3);
}

TEST(FieldTest, ANullPointerThrowsAndChangesNothing) {
  const char* const nothing = nullptr;
  Field<std::string> text;
  EXPECT_THROW(text = nothing, std::invalid_argument);
  EXPECT_FALSE(text.is_set());
  text = "a";
  EXPECT_THROW(text = nothing, std::invalid_argument);
  EXPECT_EQ(text.value(), "a");
}

// Only the address sanitizer of the preset `dev` is sure to see a mistake here.
TEST(FieldTest, TakesAPartOfItsValue) {
  Field<JsonObject> object;
  object = {{"outer", JsonObject{{"inner", 1}, {"other", "a"}}}};
  if (const auto& old = object.value()) object = old->at("outer").as_object();
  EXPECT_THAT(object.value(), Optional(JsonObject{{"inner", 1}, {"other", "a"}}));
}

TEST(FieldTest, EqualIfTheStateAndTheValueAre) {
  const ClearableField<std::string> not_set;
  ClearableField<std::string> null;
  null = nullptr;
  ClearableField<std::string> value;
  value = "a";
  EXPECT_EQ(not_set, ClearableField<std::string>());
  EXPECT_NE(not_set, null);
  EXPECT_NE(null, value);
  ClearableField<std::string> same;
  same = "a";
  EXPECT_EQ(value, same);
  same = "b";
  EXPECT_NE(value, same);
}

// What does not compile has a file in tests/compile_fail. These are the same rules for templates.
TEST(FieldTest, SaysWhatItTakes) {
  static_assert(!std::is_assignable_v<Field<bool>&, int>);
  static_assert(!std::is_assignable_v<Field<bool>&, const char*>);
  static_assert(!std::is_assignable_v<Field<std::int64_t>&, double>);
  static_assert(!std::is_assignable_v<Field<std::int64_t>&, bool>);
  static_assert(!std::is_assignable_v<Field<std::string>&, std::nullptr_t>);
  static_assert(!std::is_assignable_v<Field<std::string>&, std::nullopt_t>);
  static_assert(std::is_assignable_v<ClearableField<std::string>&, std::nullptr_t>);
  static_assert(std::is_assignable_v<Field<std::string>&, const char*>);
  static_assert(!std::is_convertible_v<std::string, Field<std::string>>);
}

}  // namespace
}  // namespace permit::test
