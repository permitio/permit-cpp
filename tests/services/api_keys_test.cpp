#include <permit/services/api_keys.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::SizeIs;
using testing::ThrowsMessage;

using ApiKeysServiceTest = ServiceTest;

constexpr const char* key_json = R"({
  "id": "1", "organization_id": "o", "owner_type": "member", "secret": "the secret of the key",
  "created_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ApiKeysServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string(R"({"data": [)") + key_json + "]}").then(200, R"({"data": []})");
  ApiKeyListOptions options;
  options.object_type = ApiKeyObjectType::env;
  std::vector<std::string> ids;
  for (const ApiKeyRead& key : client.api_keys().all(options)) ids.push_back(key.id);
  EXPECT_THAT(ids, ElementsAre("1"));
  EXPECT_EQ(server.requests().at(1).line, "GET /v2/api-key?object_type=env&page=2&per_page=100");
}

TEST_F(ApiKeysServiceTest, NoCallLooksTheScopeUp) {
  ClientOptions own = options(server);
  own.scope.reset();
  const ApiKeysService keys = Client(own).api_keys();
  server.then(200, R"({"data": []})")
      .then(200, key_json)
      .then(200, key_json)
      .then(200, key_json)
      .then(204, "")
      .then(200, key_json);
  static_cast<void>(keys.list());
  static_cast<void>(keys.get("1"));
  static_cast<void>(keys.get_environment_key("shop", "dev"));
  keys.create(ApiKeyCreate("o"));
  keys.remove("1");
  keys.rotate_secret("1");
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, "GET /v2/api-key?page=1"),
                          Field(&Received::line, "GET /v2/api-key/1"),
                          Field(&Received::line, "GET /v2/api-key/shop/dev"),
                          Field(&Received::line, "POST /v2/api-key"),
                          Field(&Received::line, "DELETE /v2/api-key/1"),
                          Field(&Received::line, "POST /v2/api-key/1/rotate-secret")));
}

// The API reads the path of this ID as the scope of the key of the client.
TEST_F(ApiKeysServiceTest, GetRefusesTheIdScope) {
  EXPECT_THAT([&] { static_cast<void>(client.api_keys().get("scope")); },
              ThrowsMessage<std::invalid_argument>(
                  "get_api_key: api_key_id is scope, which the API reads as Client::get_scope. Use "
                  "the ID of an API key"));
  EXPECT_THAT(server.requests(), IsEmpty());
}

// Each rotation revokes the secret of the one before, and nobody saw the first one.
TEST_F(ApiKeysServiceTest, RotateSecretIsSentOnceWithoutAReply) {
  server.then_drop();
  EXPECT_THROW(client.api_keys().rotate_secret("1"), ConnectionError);
  EXPECT_THAT(server.requests(), SizeIs(1));
}

TEST_F(ApiKeysServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const ApiKeysService keys = client.api_keys();
  client.close();
  ApiKeyListOptions options;
  options.project_id = "\xff";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(keys.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(keys.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(keys.get("scope")); }, is_closed);
}

}  // namespace
}  // namespace permit::test
