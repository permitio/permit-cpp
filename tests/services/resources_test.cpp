#include <permit/services/resources.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;
using testing::ThrowsMessage;

using ResourcesServiceTest = ServiceTest;

constexpr const char* resource_json = R"({
  "key": "a|b", "name": "Document", "id": "1", "organization_id": "o", "project_id": "p",
  "environment_id": "e", "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(ResourcesServiceTest, AllSendsTheFiltersWithEachPage) {
  server.then(200, std::string(R"({"data": [)") + resource_json + "]}")
      .then(200, R"({"data": []})");
  ResourceListOptions options;
  options.search = "doc";
  options.attributes = {{"level", 10}, {"owner", "billing"}};
  options.include_built_in = true;
  std::vector<std::string> keys;
  for (const ResourceRead& resource : client.resources().all(options)) keys.push_back(resource.key);
  EXPECT_THAT(keys, ElementsAre("a|b"));

  const std::string filters =
      "GET /v2/schema/p/e/resources?attr_level=10&attr_owner=billing&include_built_in=true"
      "&search=doc";
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, filters + "&page=1&per_page=100"),
                          Field(&Received::line, filters + "&page=2&per_page=100")));
}

TEST_F(ResourcesServiceTest, RefusesAnAttributeWithoutOneValueBeforeTheLoop) {
  const std::vector<JsonObject> refused = {
      {{"owner", nullptr}}, {{"owner", JsonArray{"a"}}}, {{"owner", JsonObject{}}}, {{" ", "a"}}};
  for (const JsonObject& attributes : refused) {
    ResourceListOptions options;
    options.attributes = attributes;
    EXPECT_THROW(static_cast<void>(client.resources().list(options)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(client.resources().all(options)), std::invalid_argument);
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourcesServiceTest, UpdateSendsNullOnlyForAClearedField) {
  server.then(200, resource_json);
  ResourceUpdate changes;
  changes.name = "New";
  changes.description = nullptr;
  client.resources().update("a|b", changes);
  EXPECT_EQ(server.only_request().line, "PATCH /v2/schema/p/e/resources/a%7Cb");
  EXPECT_EQ(server.only_request().body, R"({"description":null,"name":"New"})");
}

// An empty map removes all relations, so it must not look like a map that is not set.
TEST_F(ResourcesServiceTest, ReplaceSendsAnEmptyMapAndLeavesOutWhatIsNotSet) {
  server.then(200, resource_json);
  ResourceReplace replacement("Document", {{"read", ActionBlockEditable()}});
  replacement.relations = std::map<std::string, std::string>{};
  client.resources().replace("a|b", replacement);
  EXPECT_EQ(server.only_request().line, "PUT /v2/schema/p/e/resources/a%7Cb");
  EXPECT_EQ(server.only_request().body,
            R"({"actions":{"read":{}},"name":"Document","relations":{}})");
}

TEST_F(ResourcesServiceTest, RemoveRefusesAKeyThatNamesAnotherObject) {
  for (const char* key : {"doc/actions/read", "..", ""}) {
    EXPECT_THROW(client.resources().remove(key), std::invalid_argument) << key;
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourcesServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const ResourcesService resources = client.resources();
  client.close();
  ResourceListOptions options;
  options.attributes = {{"owner", nullptr}};
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(resources.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(resources.all(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
