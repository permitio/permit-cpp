#include <permit/services/elements_configs.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::HasSubstr;
using testing::ThrowsMessage;

using ElementsConfigsServiceTest = ServiceTest;

// The URL of a webhook can hold a credential too.
TEST_F(ElementsConfigsServiceTest, HidesTheWebhookInAnError) {
  const std::string url = "https://hooks.example.com/t9";
  ElementsConfigCreate config("members", "Members", ElementsType::user_management, {}, {});
  config.webhook = WebhookCreateWithElements(url);
  ElementsConfigUpdate changes({});
  WebhookUpdate webhook(url);
  webhook.bearer_token = Secret("pw7");
  changes.webhook = webhook;

  const std::string reply = R"({"detail": "cannot send pw7 to )" + url + "\"}";
  server.then(400, reply).then(400, reply);
  const ElementsConfigsService configs = client.elements_configs();
  EXPECT_THAT([&] { configs.create(config); },
              ThrowsMessage<ApiError>(HasSubstr("cannot send pw7 to [REDACTED]")));
  EXPECT_THAT([&] { configs.update("members", changes); },
              ThrowsMessage<ApiError>(HasSubstr("cannot send [REDACTED] to [REDACTED]")));
}

}  // namespace
}  // namespace permit::test
