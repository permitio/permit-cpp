#include "models/unions.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "json/body.h"

namespace permit::test {
namespace {

using detail::Codec;
using detail::InvalidReply;
using detail::read_body;
using detail::Where;
using testing::ElementsAre;
using testing::Optional;
using testing::ThrowsMessage;

ProxyConfigSecret read_secret(const std::string& json) {
  return Codec<ProxyConfigSecret>::read(read_body(json), Where{"ProxyConfigRead", "secret"});
}

TEST(ProxyConfigSecretCodecTest, ReadsATextAndHeaders) {
  const ProxyConfigSecret text = read_secret(R"("********")");
  EXPECT_EQ(text, ProxyConfigSecret::stored("********"));
  EXPECT_EQ(text.mechanism(), std::nullopt);
  const ProxyConfigSecret headers = read_secret(R"({"X-Key":"k3y"})");
  EXPECT_EQ(headers, ProxyConfigSecret::headers({{"X-Key", "k3y"}}));
  EXPECT_EQ(headers.mechanism(), AuthMechanism(AuthMechanism::headers));
}

TEST(ProxyConfigSecretCodecTest, RefusesAnotherTypeWithoutItsContent) {
  for (const char* json : {"1", "true", "null", R"(["t0ken"])"}) {
    EXPECT_THAT([&] { static_cast<void>(read_secret(json)); },
                ThrowsMessage<InvalidReply>("ProxyConfigRead.secret must be a text or an object"));
  }
  EXPECT_THAT([] { static_cast<void>(read_secret(R"({"X-Key":1})")); },
              ThrowsMessage<InvalidReply>("ProxyConfigRead.secret must be a text"));
}

TEST(ProxyConfigSecretCodecTest, WritesWhatItReads) {
  for (const std::string json : {R"("anna:pw")", R"({"X-A":"1","X-B":"2"})", R"({})", R"("")"}) {
    EXPECT_EQ(Codec<ProxyConfigSecret>::write(read_secret(json)).dump(), json);
  }
}

ClearableField<std::vector<std::string>> read_audience(const std::string& json) {
  const Json object = read_body(json);
  const detail::ObjectReader in(object, "JwksConfig");
  ClearableField<std::vector<std::string>> out;
  detail::read_texts(in, Where{"JwksConfig", "audience"}, out);
  return out;
}

TEST(ReadTextsTest, OneTextIsAListOfOne) {
  EXPECT_THAT(read_audience(R"({"audience":"a"})").value(), Optional(ElementsAre("a")));
  EXPECT_THAT(read_audience(R"({"audience":["b","a"]})").value(), Optional(ElementsAre("b", "a")));
  EXPECT_THAT(read_audience(R"({"audience":[]})").value(), Optional(ElementsAre()));
}

TEST(ReadTextsTest, AFieldThatIsMissingOrNullIsNotSet) {
  EXPECT_FALSE(read_audience("{}").is_set());
  EXPECT_FALSE(read_audience(R"({"audience":null})").is_set());
}

TEST(ReadTextsTest, RefusesAnotherType) {
  EXPECT_THAT([] { static_cast<void>(read_audience(R"({"audience":1})")); },
              ThrowsMessage<InvalidReply>("JwksConfig.audience must be a list"));
  EXPECT_THAT([] { static_cast<void>(read_audience(R"({"audience":["a",1]})")); },
              ThrowsMessage<InvalidReply>("JwksConfig.audience must be a text"));
}

}  // namespace
}  // namespace permit::test
