#include "json/codec.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "json/body.h"

namespace permit::test {
namespace {

using detail::Codec;
using detail::InvalidReply;
using detail::ObjectReader;
using detail::ObjectWriter;
using detail::read_body;
using detail::Where;
using testing::ElementsAre;
using testing::ThrowsMessage;

/// Reads the JSON text as the field `key` of the model `Thing`.
template <class T>
T read(const std::string& json) {
  return Codec<T>::read(read_body(json), Where{"Thing", "key"});
}

template <class T>
void expect_refused(const std::vector<std::string>& texts, const std::string& problem) {
  for (const std::string& json : texts) {
    EXPECT_THAT([&] { static_cast<void>(read<T>(json)); },
                ThrowsMessage<InvalidReply>("Thing.key " + problem))
        << json;
  }
}

TEST(CodecTest, ReadsBasicValues) {
  EXPECT_EQ(read<std::string>(R"("anna")"), "anna");
  EXPECT_EQ(read<Secret>(R"("s3cret")").reveal(), "s3cret");
  EXPECT_TRUE(read<bool>("true"));
  EXPECT_FALSE(read<bool>("false"));
  EXPECT_EQ(read<std::int64_t>("-9223372036854775808"), std::numeric_limits<std::int64_t>::min());
  EXPECT_EQ(read<Json>("[1.50]").dump(), "[1.50]");
  EXPECT_EQ(read<JsonObject>(R"({"a":1})").at("a").as_int64(), 1);
}

TEST(CodecTest, RefusesAnotherType) {
  expect_refused<std::string>({"1", "true", "null", "{}", R"(["a"])"}, "must be a text");
  expect_refused<Secret>({"1", "null"}, "must be a text");
  expect_refused<bool>({R"("true")", "1", "0", "null", "[]", "{}"}, "must be true or false");
  expect_refused<std::int64_t>({R"("1")", "true", "null", "[1]"}, "must be an integer");
  expect_refused<JsonObject>({"[]", "null", R"("a")"}, "must be an object");
  expect_refused<std::vector<std::string>>({R"("a")", "{}", "null"}, "must be a list");
  expect_refused<std::map<std::string, bool>>({"[]", "null"}, "must be an object");
}

TEST(CodecTest, RefusesANumberThatIsNoIntegerOf64Bits) {
  expect_refused<std::int64_t>({"1.5", "1.0", "1e3", "9223372036854775808"},
                               "must be an integer of up to 64 bits");
}

TEST(CodecTest, ReadsListsAndMaps) {
  EXPECT_THAT(read<std::vector<std::string>>(R"(["b","a"])"), ElementsAre("b", "a"));
  const auto levels = read<std::map<std::string, std::vector<std::string>>>(R"({"L":["a"]})");
  EXPECT_THAT(levels.at("L"), ElementsAre("a"));
  expect_refused<std::vector<std::string>>({R"(["a",null])"}, "must be a text");
  expect_refused<std::map<std::string, std::string>>({R"({"a":1})"}, "must be a text");
}

TEST(CodecTest, AValueWithoutAFieldHasTheNameOfTheWhole) {
  EXPECT_THAT(
      [] { static_cast<void>(Codec<std::vector<bool>>::read(Json(), Where{"the reply", ""})); },
      ThrowsMessage<InvalidReply>("the reply must be a list"));
}

TEST(ObjectReaderTest, AModelIsAnObject) {
  EXPECT_THAT([] { static_cast<void>(ObjectReader(Json(JsonArray{}), "Thing")); },
              ThrowsMessage<InvalidReply>("Thing must be an object"));
}

TEST(ObjectReaderTest, ARequiredFieldHasToBeThere) {
  const Json json = read_body(R"({"a":"x","none":null})");
  const ObjectReader in(json, "Thing");
  std::string out;
  in.required("a", out);
  EXPECT_EQ(out, "x");
  EXPECT_THAT([&] { in.required("none", out); },
              ThrowsMessage<InvalidReply>("Thing.none is missing"));
  EXPECT_THAT([&] { in.required("b", out); }, ThrowsMessage<InvalidReply>("Thing.b is missing"));
}

TEST(ObjectReaderTest, ARequiredFieldThatCanBeNullHasToBeThere) {
  const Json json = read_body(R"({"a":"x","none":null})");
  const ObjectReader in(json, "Thing");
  std::optional<std::string> out;
  in.required_or_null("none", out);
  EXPECT_EQ(out, std::nullopt);
  in.required_or_null("a", out);
  EXPECT_EQ(out, "x");
  EXPECT_THAT([&] { in.required_or_null("b", out); },
              ThrowsMessage<InvalidReply>("Thing.b is missing"));
}

TEST(ObjectReaderTest, AnOptionalFieldCanBeMissingOrNull) {
  const Json json = read_body(R"({"a":"x","none":null,"number":1})");
  const ObjectReader in(json, "Thing");
  std::optional<std::string> out;
  in.optional("b", out);
  in.optional("none", out);
  EXPECT_EQ(out, std::nullopt);
  in.optional("a", out);
  EXPECT_EQ(out, "x");
  EXPECT_THAT([&] { in.optional("number", out); },
              ThrowsMessage<InvalidReply>("Thing.number must be a text"));
}

TEST(ObjectReaderTest, AFieldOfARequestIsNotSetForNull) {
  const Json json = read_body(R"({"a":"x","none":null})");
  const ObjectReader in(json, "Thing");
  ClearableField<std::string> field;
  in.optional("b", field);
  EXPECT_FALSE(field.is_set());
  in.optional("none", field);
  EXPECT_FALSE(field.is_set());
  in.optional("a", field);
  EXPECT_EQ(field.value(), "x");
}

TEST(ObjectReaderTest, AFieldWithADefaultKeepsIt) {
  const Json json = read_body(R"({"none":null,"flag":false})");
  const ObjectReader in(json, "Thing");
  bool flag = true;
  in.defaulted("b", flag);
  in.defaulted("none", flag);
  EXPECT_TRUE(flag);
  in.defaulted("flag", flag);
  EXPECT_FALSE(flag);
}

TEST(ObjectWriterTest, LeavesOutWhatIsNotSet) {
  ClearableField<std::string> cleared;
  cleared = nullptr;
  Field<std::vector<std::string>> list;
  list = std::vector<std::string>{};
  ObjectWriter out("Thing");
  out.add("key", std::string("a"));
  out.add("not_set", Field<std::string>());
  out.add("cleared", cleared);
  out.add("list", list);
  EXPECT_EQ(out.finish().dump(), R"({"cleared":null,"key":"a","list":[]})");
}

TEST(ObjectWriterTest, ARequiredFieldThatClearsHasToBeSet) {
  ClearableField<std::string> field;
  ObjectWriter out("UserInviteUpdate");
  EXPECT_THAT([&] { out.add_required("key", field); },
              ThrowsMessage<std::invalid_argument>("UserInviteUpdate.key is not set. Assign a "
                                                   "value, or nullptr to clear it"));
  field = nullptr;
  out.add_required("key", field);
  field = "a";
  out.add_required("email", field);
  EXPECT_EQ(out.finish().dump(), R"({"email":"a","key":null})");
}

TEST(ObjectWriterTest, AKeyIsNotBlank) {
  const ObjectWriter out("Thing");
  for (const std::string blank : {"", " \t", "\xC2\xA0"}) {
    Field<std::string> field;
    field = blank;
    ClearableField<std::string> clearable;
    clearable = blank;
    EXPECT_THAT([&] { out.require_text("key", blank); },
                ThrowsMessage<std::invalid_argument>("Thing.key is blank. Give it a value"));
    EXPECT_THAT([&] { out.require_text("key", field); },
                ThrowsMessage<std::invalid_argument>("Thing.key is blank. Give it a value, or "
                                                     "leave it out"));
    EXPECT_THAT([&] { out.require_text("key", clearable); },
                ThrowsMessage<std::invalid_argument>("Thing.key is blank. Give it a value, or "
                                                     "nullptr to clear it"));
  }
}

TEST(ObjectWriterTest, AKeyCanBeNotSetOrNull) {
  const ObjectWriter out("Thing");
  ClearableField<std::string> cleared;
  cleared = nullptr;
  Field<std::string> field;
  EXPECT_NO_THROW(out.require_text("key", cleared));
  EXPECT_NO_THROW(out.require_text("key", field));
  field = " a";
  EXPECT_NO_THROW(out.require_text("key", field));
  EXPECT_NO_THROW(out.require_text("key", std::string("a")));
}

TEST(ObjectWriterTest, WritesNullOrAnotherValueForWhatIsNotSet) {
  Field<bool> flag;
  Field<std::string> text;
  ObjectWriter out("Thing");
  out.add_or_null("a", text);
  out.add_or("b", flag, false);
  flag = true;
  text = "x";
  out.add_or_null("c", text);
  out.add_or("d", flag, false);
  EXPECT_EQ(out.finish().dump(), R"({"a":null,"b":false,"c":"x","d":true})");
}

TEST(CodecTest, WritesListsAndMaps) {
  const std::map<std::string, std::vector<std::string>> levels{{"L", {"b", "a"}}, {"M", {}}};
  EXPECT_EQ((Codec<std::map<std::string, std::vector<std::string>>>::write(levels).dump()),
            R"({"L":["b","a"],"M":[]})");
  EXPECT_EQ(Codec<Secret>::write(Secret("s3cret")).dump(), R"("s3cret")");
  EXPECT_EQ(Codec<std::int64_t>::write(7).dump(), "7");
}

}  // namespace
}  // namespace permit::test
