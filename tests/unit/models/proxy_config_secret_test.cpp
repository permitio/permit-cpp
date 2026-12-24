#include <permit/proxy_config_secret.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

namespace permit::test {
namespace {

using testing::AllOf;
using testing::HasSubstr;
using testing::Not;
using testing::ThrowsMessage;

constexpr const char* mask = "********";

TEST(ProxyConfigSecretTest, ATokenIsABearer) {
  const auto secret = ProxyConfigSecret::bearer("t0ken");
  EXPECT_EQ(secret.text(), Secret("t0ken"));
  EXPECT_EQ(secret.header_values(), std::nullopt);
  EXPECT_EQ(secret.mechanism(), AuthMechanism(AuthMechanism::bearer));
}

TEST(ProxyConfigSecretTest, AUserNameAndAPasswordHaveAColonBetweenThem) {
  const auto secret = ProxyConfigSecret::basic("anna", "p:w");
  EXPECT_EQ(secret.text(), Secret("anna:p:w"));
  EXPECT_EQ(secret.mechanism(), AuthMechanism(AuthMechanism::basic));
}

TEST(ProxyConfigSecretTest, AUserNameHasNoColon) {
  EXPECT_THAT([] { static_cast<void>(ProxyConfigSecret::basic("an:na", "pw")); },
              ThrowsMessage<std::invalid_argument>(
                  AllOf(HasSubstr("username holds a colon"), Not(HasSubstr("an:na")))));
}

TEST(ProxyConfigSecretTest, HeadersHaveTheirNames) {
  const auto secret = ProxyConfigSecret::headers({{"X-Key", "k3y"}});
  EXPECT_EQ(secret.text(), std::nullopt);
  const std::map<std::string, Secret> expected{{"X-Key", Secret("k3y")}};
  EXPECT_EQ(secret.header_values(), expected);
  EXPECT_EQ(secret.mechanism(), AuthMechanism(AuthMechanism::headers));
}

TEST(ProxyConfigSecretTest, ATextThatWasReadHasNoMechanism) {
  const auto secret = ProxyConfigSecret::stored("anna:pw");
  EXPECT_EQ(secret.text(), Secret("anna:pw"));
  EXPECT_EQ(secret.mechanism(), std::nullopt);
}

TEST(ProxyConfigSecretTest, TheMaskHasNoMechanism) {
  EXPECT_EQ(ProxyConfigSecret::bearer(mask).mechanism(), std::nullopt);
  EXPECT_EQ(ProxyConfigSecret::bearer(mask), ProxyConfigSecret::stored(mask));
}

TEST(ProxyConfigSecretTest, OnlyTheCredentialIsCompared) {
  EXPECT_TRUE(ProxyConfigSecret::bearer("a:b") == ProxyConfigSecret::basic("a", "b"));
  EXPECT_TRUE(ProxyConfigSecret::bearer("a") != ProxyConfigSecret::bearer("b"));
  EXPECT_TRUE(ProxyConfigSecret::bearer("a") != ProxyConfigSecret::headers({{"a", "a"}}));
}

}  // namespace
}  // namespace permit::test
