#include "json/print.h"

#include <gtest/gtest.h>
#include <chrono>
#include <cstdint>
#include <locale>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace permit::test {
namespace {

using detail::ModelText;

/// A model as the emitter prints it.
struct Role {
  std::string key;
};
std::ostream& operator<<(std::ostream& out, const Role& role) {
  return out << ModelText("Role").add("key", role.key).finish();
}

TEST(PrintTest, PrintsOnlyTheFieldsThatAreSet) {
  Field<std::string> set;
  set = "Anna";
  ClearableField<std::string> cleared;
  cleared = nullptr;
  EXPECT_EQ(ModelText("UserUpdate")
                .add("first_name", set)
                .add("last_name", Field<std::string>())
                .add("email", cleared)
                .add("status", std::optional<std::string>())
                .add("role", std::optional<std::string>("admin"))
                .finish(),
            "UserUpdate{first_name=Anna, email=null, role=admin}");
  EXPECT_EQ(ModelText("UserUpdate").finish(), "UserUpdate{}");
}

TEST(PrintTest, HidesSecretsAndPersonalFields) {
  Field<std::string> email;
  email = "anna@example.com";
  ClearableField<JsonObject> cleared;
  cleared = nullptr;
  EXPECT_EQ(ModelText("ApiKeyRead")
                .add("secret", Secret("s3cret"))
                .add("more", std::vector<Secret>{Secret("s3cret")})
                .hide("email", email)
                .hide("attributes", JsonObject{{"level", 3}})
                .hide("name", std::optional<std::string>("Anna"))
                .hide("not_there", std::optional<std::string>())
                .hide("not_set", Field<std::string>())
                .hide("cleared", cleared)
                .finish(),
            "ApiKeyRead{secret=[REDACTED], more=[[REDACTED]], email=[REDACTED], "
            "attributes=[REDACTED], name=[REDACTED], cleared=null}");
}

TEST(PrintTest, PrintsEachKindOfValue) {
  EXPECT_EQ(
      ModelText("Thing")
          .add("flag", true)
          .add("count", std::int64_t{1234567})
          .add("at", Timestamp(std::chrono::microseconds(1)))
          .add("list", std::vector<std::string>{"a", "b"})
          .add("none", std::vector<std::string>())
          .add("map", std::map<std::string, std::vector<std::string>>{{"x", {"a"}}, {"y", {}}})
          .add("roles", std::vector<Role>{{"admin"}, {"editor"}})
          .finish(),
      "Thing{flag=true, count=1234567, at=1970-01-01T00:00:00.000001Z, list=[a, b], none=[], "
      "map={x=[a], y=[]}, roles=[Role{key=admin}, Role{key=editor}]}");
}

TEST(PrintTest, PrintsAnyJson) {
  const Json value(JsonObject{{"a", JsonArray{1.5, nullptr, true, "x"}}, {"b", JsonObject{}}});
  EXPECT_EQ(ModelText("Thing").add("value", value).add("object", value.as_object()).finish(),
            "Thing{value={a=[1.5, null, true, x], b={}}, object={a=[1.5, null, true, x], b={}}}");
}

TEST(PrintTest, IsOneLineOfValidUtf8) {
  EXPECT_EQ(ModelText("Thing")
                .add("text", std::string("a\r\nThing{b=c}\x1B[2J\xFF"))
                .add("map", std::map<std::string, std::string>{{"x\ny", "z"}})
                .add("json", Json(JsonObject{{"\n", "\xC3"}}))
                .finish(),
            "Thing{text=a Thing{b=c} [2J\xEF\xBF\xBD, map={x y=z}, json={ =\xEF\xBF\xBD}}");
}

TEST(PrintTest, PrintsATimeOfEachYear) {
  EXPECT_EQ(ModelText("Thing").add("at", (Timestamp::max)()).finish(),
            "Thing{at=294247-01-10T04:00:54.775807Z}");
  EXPECT_EQ(ModelText("Thing").add("at", (Timestamp::min)()).finish(),
            "Thing{at=-290308-12-21T19:59:05.224192Z}");
}

TEST(PrintTest, TheLocaleDoesNotChangeANumber) {
  class Dots : public std::numpunct<char> {
   protected:
    [[nodiscard]] char do_thousands_sep() const override { return '.'; }
    [[nodiscard]] std::string do_grouping() const override { return "\3"; }
  };
  const std::locale before = std::locale::global(std::locale(std::locale(), new Dots));
  const std::string text = ModelText("Thing").add("count", std::int64_t{1234567}).finish();
  std::locale::global(before);
  EXPECT_EQ(text, "Thing{count=1234567}");
}

}  // namespace
}  // namespace permit::test
