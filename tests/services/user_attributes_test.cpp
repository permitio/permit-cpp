#include <permit/services/user_attributes.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;

using UserAttributesServiceTest = ServiceTest;

constexpr const char* attribute_json = R"({
  "key": "age", "type": "number", "resource_key": "__user", "built_in": false, "id": "1",
  "resource_id": "2", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(UserAttributesServiceTest, GetSendsTheKeyAsOneSegment) {
  server.then(200, attribute_json);
  EXPECT_EQ(client.user_attributes().get("a|b").type, AttributeType::number);
  EXPECT_EQ(server.only_request().line, "GET /v2/schema/p/e/users/attributes/a%7Cb");
}

TEST_F(UserAttributesServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string("[") + attribute_json + "]").then(200, "[]");
  std::vector<std::string> keys;
  for (const ResourceAttributeRead& attribute : client.user_attributes().all()) {
    keys.push_back(attribute.key);
  }
  EXPECT_THAT(keys, ElementsAre("age"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/schema/p/e/users/attributes?page=2&per_page=100");
}

TEST_F(UserAttributesServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, attribute_json).then(200, attribute_json);
  ResourceAttributeUpdate changes;
  changes.type = AttributeType::number;
  client.user_attributes().update("age", changes);
  changes.description = nullptr;
  client.user_attributes().update("age", changes);
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::body, R"({"type":"number"})"),
                          Field(&Received::body, R"({"description":null,"type":"number"})")));
}

}  // namespace
}  // namespace permit::test
