#include <permit/models/enums.h>

#include <gtest/gtest.h>
#include <sstream>
#include <string>

#include "generated/codecs.h"
#include "json/print.h"

namespace permit::test {
namespace {

template <class T>
std::string printed(const T& value) {
  std::ostringstream out;
  out << value;
  return out.str();
}

TEST(EnumTest, AConstantHasTheTextOfTheApi) {
  EXPECT_EQ(UserStatus(UserStatus::active).value(), "active");
  EXPECT_EQ(AuthMechanism(AuthMechanism::headers).value(), "Headers");
  EXPECT_EQ(ApiErrorCode(ApiErrorCode::policy_build_not_recorded).value(),
            "POLICY_BUILD_NOT_RECORDED");
  EXPECT_EQ(AttributeType(AttributeType::bool_).value(), "bool");
  EXPECT_EQ(MappingRuleHttpMethod(MappingRuleHttpMethod::delete_).value(), "delete");
}

TEST(EnumTest, ItComparesWithAConstant) {
  const UserStatus status("pending");
  EXPECT_TRUE(status == UserStatus::pending);
  EXPECT_TRUE(status != UserStatus::active);
  EXPECT_FALSE(status != UserStatus("pending"));
}

TEST(EnumTest, ItKeepsAValueThatThisVersionDoesNotKnow) {
  const UserStatus status("suspended");
  EXPECT_FALSE(status.is_known());
  EXPECT_EQ(status.value(), "suspended");
  EXPECT_TRUE(status != UserStatus::active);
  EXPECT_TRUE(UserStatus("active").is_known());
  EXPECT_FALSE(UserStatus("ACTIVE").is_known());
}

TEST(EnumTest, ItIsReadAndWrittenAsAText) {
  const detail::Where where{"UserInviteRead", "status"};
  const auto status = detail::Codec<UserInviteStatus>::read(Json("a new one"), where);
  EXPECT_EQ(status.value(), "a new one");
  EXPECT_EQ(detail::Codec<UserInviteStatus>::write(status), Json("a new one"));
  EXPECT_THROW(static_cast<void>(detail::Codec<UserInviteStatus>::read(Json(1), where)),
               detail::InvalidReply);
}

TEST(EnumTest, ItPrintsOneLine) {
  EXPECT_EQ(printed(UserStatus(UserStatus::active)), "active");
  EXPECT_EQ(printed(UserStatus("a\nforged line")), "a forged line");
}

TEST(EnumTest, AConstantPrintsTheTextOfTheApi) {
  EXPECT_EQ(printed(UserStatus::active), "active");
  EXPECT_EQ(printed(AuthMechanism::headers), "Headers");
}

}  // namespace
}  // namespace permit::test
