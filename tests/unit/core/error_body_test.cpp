#include "core/error_body.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <string>

namespace permit::test {
namespace {

using detail::ErrorBody;
using detail::read_error_body;
using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::Optional;
using testing::SizeIs;

auto field(const std::string& location, const std::string& message) {
  return testing::AllOf(Field(&FieldError::location, location),
                        Field(&FieldError::message, message));
}

void expect_empty(const ErrorBody& body) {
  EXPECT_FALSE(body.id);
  EXPECT_FALSE(body.title);
  EXPECT_FALSE(body.code);
  EXPECT_FALSE(body.message);
  EXPECT_THAT(body.fields, IsEmpty());
  EXPECT_TRUE(body.additional_info.is_null());
  EXPECT_FALSE(body.is_unknown_path);
}

TEST(ErrorBodyTest, ReadsTheErrorOfTheApi) {
  const ErrorBody body = read_error_body(
      R"({"id": "req-1", "title": "The title", "error_code": "INVALID_INPUT", "message": "Wrong",
          "support_link": null, "additional_info": {"reports": [
            {"code": "UNDECLARED_REFERENCE", "message": "no such attribute",
             "reference": "subject.agee", "surface": null}], "n": 9007199254740993}})");
  EXPECT_THAT(body.id, Optional(std::string("req-1")));
  EXPECT_THAT(body.title, Optional(std::string("The title")));
  EXPECT_THAT(body.code, Optional(std::string("INVALID_INPUT")));
  EXPECT_THAT(body.message, Optional(std::string("Wrong")));
  ASSERT_THAT(body.fields, ElementsAre(field("subject.agee", "no such attribute")));
  EXPECT_THAT(body.fields[0].type, Optional(std::string("UNDECLARED_REFERENCE")));
  EXPECT_EQ(body.additional_info.as_object().at("n").as_int64(), 9007199254740993);
}

TEST(ErrorBodyTest, ReadsATextAsDetail) {
  EXPECT_THAT(read_error_body(R"({"detail": "You may not"})").message,
              Optional(std::string("You may not")));
  EXPECT_THAT(read_error_body(R"({"detail": "less", "message": "more"})").message,
              Optional(std::string("more")));
  EXPECT_THAT(read_error_body(R"({"detail": {"error": "It is built in"}})").message,
              Optional(std::string("It is built in")));
}

TEST(ErrorBodyTest, ReadsTheFieldsThatFailed) {
  EXPECT_THAT(
      read_error_body(R"({"detail": [{"loc": ["body", 0, "email"], "msg": "not valid", "type": "v"},
                                     {"loc": ["body", "key"], "msg": "too long"}]})")
          .fields,
      ElementsAre(field("body.0.email", "not valid"), field("body.key", "too long")));
  EXPECT_THAT(read_error_body(R"({"detail": {"errors": {
                  "error-0": {"message": "Field required", "location": ["conditions", 0, "a"]},
                  "error-1": {"message": "no place"},
                  "other": {"message": "not read"}}}})")
                  .fields,
              ElementsAre(field("conditions.0.a", "Field required"), field("", "no place")));
}

TEST(ErrorBodyTest, ReadsTheFieldsThatFailedInAdditionalInfo) {
  for (const char* info : {R"({"errors": {"error-0": {"loc": ["body", "key"], "msg": "bad"}}})",
                           R"({"errors": [{"loc": ["body", "key"], "msg": "bad"}]})",
                           R"({"error": [{"location": ["body", "key"], "message": "bad"}]})",
                           R"({"reports": [{"reference": "body.key", "message": "bad"}]})"}) {
    SCOPED_TRACE(info);
    const ErrorBody body = read_error_body(std::string(R"({"additional_info": )") + info + "}");
    EXPECT_THAT(body.fields, ElementsAre(field("body.key", "bad")));
  }
}

TEST(ErrorBodyTest, ATextInAdditionalInfoIsNoMessage) {
  const ErrorBody body =
      read_error_body(R"({"title": "The title", "additional_info": {"error": "text"}})");
  EXPECT_FALSE(body.message);
  EXPECT_THAT(body.fields, IsEmpty());
}

TEST(ErrorBodyTest, NeverReadsWhatTheCallerSent) {
  const ErrorBody body = read_error_body(
      R"({"detail": {"token": "sent", "errors": [{"loc": ["a"], "msg": "m", "input": "sent",
          "token": "sent"}]}, "token": "sent", "input": "sent"})");
  EXPECT_FALSE(body.message);
  ASSERT_THAT(body.fields, SizeIs(1));
  EXPECT_THAT(body.fields[0], field("a", "m"));
  EXPECT_FALSE(body.fields[0].type);
}

TEST(ErrorBodyTest, ABodyOfAnotherFormGivesNothing) {
  for (const char* body :
       {"", "<html>private-text</html>", "private-text", "null", "1", "true", R"(["private-text"])",
        R"("private-text")", R"({"message":"private-text")", "{message: 'private-text'}",
        "{\"message\":\"private-text\xFF\"}", R"({"message":"a","message":"b"})"}) {
    SCOPED_TRACE(body);
    expect_empty(read_error_body(body));
  }
}

TEST(ErrorBodyTest, APartOfAnotherTypeIsLeftOut) {
  expect_empty(read_error_body(
      R"({"id": 1, "title": [], "error_code": {}, "message": {"a": "private-text"}, "detail": 5})"));
  expect_empty(read_error_body(
      R"({"detail": [null, 1, "private-text", {"loc": "private-text"}, {"msg": 1}, []]})"));
  expect_empty(read_error_body(R"({"detail": {"errors": {"a": 1, "error-0": "x"}}})"));
  EXPECT_THAT(read_error_body(R"({"detail": [{"loc": "x", "msg": "m", "type": 1}]})").fields,
              ElementsAre(field("", "m")));
}

TEST(ErrorBodyTest, KnowsTheAnswerForAnUnknownPath) {
  EXPECT_TRUE(read_error_body(R"({"detail":"Not Found"})").is_unknown_path);
  EXPECT_FALSE(read_error_body(R"({"detail":"Not found"})").is_unknown_path);
  EXPECT_FALSE(read_error_body(R"({"detail":"Not Found","id":"1"})").is_unknown_path);
  EXPECT_FALSE(read_error_body(R"({"message":"Not Found"})").is_unknown_path);
}

TEST(ErrorBodyTest, AdditionalInfoCanBeAnyValue) {
  EXPECT_EQ(read_error_body(R"({"additional_info": "text"})").additional_info, Json("text"));
  EXPECT_EQ(read_error_body(R"({"additional_info": [1, true]})").additional_info,
            Json(JsonArray{1, true}));
  EXPECT_TRUE(read_error_body(R"({"additional_info": null})").additional_info.is_null());
}

std::string object_of(const std::string& first, const std::string& second) {
  return "{" + first + " , " + second + "}";
}

TEST(ErrorBodyTest, AdditionalInfoThatCannotBeReadDoesNotHideTheRest) {
  const std::string rest =
      R"("id": "req-1", "error_code": "NOT_FOUND", "message": "\"additional_info\": {")";
  for (const std::string& info :
       {std::string(R"({"a": 1, "a": 2})"), std::string(R"({"a": "}\"", "b": ["\ud800", 1]})"),
        std::string("1e400"), std::string(1001, '9'), std::string("\"\xFF\""),
        std::string(230, '[') + std::string(230, ']')}) {
    const std::string member = R"("additional_info" : )" + info;
    for (const std::string& body : {object_of(rest, member), object_of(member, rest)}) {
      SCOPED_TRACE(body);
      const ErrorBody error = read_error_body(body);
      EXPECT_THAT(error.id, Optional(std::string("req-1")));
      EXPECT_THAT(error.code, Optional(std::string("NOT_FOUND")));
      EXPECT_THAT(error.message, Optional(std::string(R"("additional_info": {)")));
      EXPECT_TRUE(error.additional_info.is_null());
    }
  }
}

TEST(ErrorBodyTest, ABodyThatIsCutGivesNothing) {
  const std::string body = R"({"message": "m", "additional_info": {"a": ["x", {"b": "\"c"}]}})";
  for (std::size_t size = 0; size < body.size(); ++size) {
    SCOPED_TRACE(size);
    expect_empty(read_error_body(body.substr(0, size)));
  }
  EXPECT_THAT(read_error_body(body).message, Optional(std::string("m")));
}

}  // namespace
}  // namespace permit::test
