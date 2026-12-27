#include <permit/services/resource_attributes.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;

using ResourceAttributesServiceTest = ServiceTest;

constexpr const char* attribute_json = R"({
  "key": "pages", "type": "number", "resource_key": "document", "built_in": false, "id": "1",
  "resource_id": "2", "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

// Both are texts, so the compiler does not find two that are in the wrong places.
TEST_F(ResourceAttributesServiceTest, TheResourceComesBeforeTheAttribute) {
  server.then(200, attribute_json).then(200, attribute_json).then(204, "");
  const ResourceAttributesService attributes = client.resource_attributes();
  EXPECT_EQ(attributes.get("a b", "c|d").type, AttributeType::number);
  attributes.update("document", "pages", ResourceAttributeUpdate());
  attributes.remove("document", "pages");
  EXPECT_THAT(
      server.requests(),
      ElementsAre(
          Field(&Received::line, "GET /v2/schema/p/e/resources/a%20b/attributes/c%7Cd"),
          Field(&Received::line, "PATCH /v2/schema/p/e/resources/document/attributes/pages"),
          Field(&Received::line, "DELETE /v2/schema/p/e/resources/document/attributes/pages")));
}

TEST_F(ResourceAttributesServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string("[") + attribute_json + "]").then(200, "[]");
  std::vector<std::string> keys;
  for (const ResourceAttributeRead& attribute : client.resource_attributes().all("document")) {
    keys.push_back(attribute.key);
  }
  EXPECT_THAT(keys, ElementsAre("pages"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/schema/p/e/resources/document/attributes?page=2&per_page=100");
}

TEST_F(ResourceAttributesServiceTest, ABlankResourceIsRefusedWhenTheLoopStarts) {
  const ResourceAttributesService attributes = client.resource_attributes();
  EXPECT_THROW(static_cast<void>(attributes.all(" ").begin()), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceAttributesServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, attribute_json).then(200, attribute_json);
  ResourceAttributeUpdate changes;
  changes.type = AttributeType::number;
  client.resource_attributes().update("document", "pages", changes);
  changes.description = nullptr;
  client.resource_attributes().update("document", "pages", changes);
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::body, R"({"type":"number"})"),
                          Field(&Received::body, R"({"description":null,"type":"number"})")));
}

}  // namespace
}  // namespace permit::test
