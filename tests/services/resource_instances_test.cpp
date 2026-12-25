#include <permit/services/resource_instances.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <cstdint>
#include <limits>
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
using testing::Property;
using testing::Throws;
using testing::ThrowsMessage;

using ResourceInstancesServiceTest = ServiceTest;

/// An instance with these attributes, as the API returns it.
std::string instance_json(const std::string& attributes) {
  return R"({"key": "a b", "resource": "document", "tenant": "acme", "id": "1", "resource_id": "2",
    "tenant_id": "3", "organization_id": "o", "project_id": "p", "environment_id": "e",
    "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z", "attributes": )" +
         attributes + "}";
}

TEST_F(ResourceInstancesServiceTest, GetSendsTheInstanceWithItsResourceAsOneSegment) {
  server.then(200, instance_json("{}"));
  EXPECT_EQ(client.resource_instances().get("document:a b").resource, "document");
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/resource_instances/document%3Aa%20b");
}

// The API reads the path of this key as the detailed list.
TEST_F(ResourceInstancesServiceTest, GetTakesTheKeyDetailedOnlyWithItsResource) {
  ClientOptions through_the_pdp = options(server);
  through_the_pdp.facts_via_pdp = true;
  const auto is_refused = ThrowsMessage<std::invalid_argument>(
      "get_resource_instance: instance_id is detailed, which the API reads as list_detailed. Name "
      "the instance with its resource, such as document:detailed, or use its ID");
  for (const Client& each : {client, Client(through_the_pdp)}) {
    EXPECT_THAT([&] { static_cast<void>(each.resource_instances().get("detailed")); }, is_refused);
  }
  EXPECT_THAT(server.requests(), IsEmpty());

  server.then(200, instance_json("{}"));
  static_cast<void>(client.resource_instances().get("document:detailed"));
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/resource_instances/document%3Adetailed");
}

// A program that looked for keys and found none must not get every instance.
TEST_F(ResourceInstancesServiceTest, AllRefusesASearchForNothingBeforeTheLoop) {
  const ResourceInstancesService instances = client.resource_instances();
  const std::vector<std::string> nothing{};
  const std::vector<std::string> with_a_blank{"doc-1", " "};
  for (const auto& search : {nothing, with_a_blank}) {
    ResourceInstanceListOptions options;
    options.search = search;
    EXPECT_THROW(static_cast<void>(instances.all(options)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(instances.all_detailed(options)), std::invalid_argument);
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ResourceInstancesServiceTest, AttributesKeepEveryDigitOfAnInteger) {
  const std::string digits =
      R"({"above":9007199254740993,"max":18446744073709551615,"min":-9223372036854775808})";
  const JsonObject attributes{{"above", 9007199254740993},
                              {"max", std::numeric_limits<std::uint64_t>::max()},
                              {"min", std::numeric_limits<std::int64_t>::min()}};
  server.then(200, instance_json(digits)).then(200, instance_json(digits));

  ResourceInstanceCreate instance("a b", "document", "acme");
  instance.attributes = attributes;
  EXPECT_EQ(client.resource_instances().create(instance).attributes, attributes);
  ResourceInstanceUpdate changes;
  changes.attributes = attributes;
  EXPECT_EQ(client.resource_instances().update("document:a b", changes).attributes, attributes);

  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::body, R"({"attributes":)" + digits +
                                                     R"(,"key":"a b","resource":"document",)" +
                                                     R"("tenant":"acme"})"),
                          Field(&Received::body, R"({"attributes":)" + digits + "}")));
}

TEST_F(ResourceInstancesServiceTest, RefusesANumberThatTheApiCannotStore) {
  ResourceInstanceCreate instance("doc-1", "document", "acme");
  instance.attributes = {{"size", 18446744073709551616.0}};
  EXPECT_THROW(client.resource_instances().create(instance), std::invalid_argument);
  EXPECT_THROW(client.resource_instances().bulk_replace({instance}), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(ResourceInstancesServiceTest, TheApiRefusesABulkCallWithoutInstances) {
  const std::string refusal = R"({"detail": "No operations requested"})";
  server.then(400, refusal).then(400, refusal);
  const ResourceInstancesService instances = client.resource_instances();
  const auto is_refused = Throws<ApiError>(Property(&ApiError::status, 400));
  EXPECT_THAT([&] { instances.bulk_replace({}); }, is_refused);
  EXPECT_THAT([&] { instances.bulk_delete({}); }, is_refused);
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::body, R"({"operations":[]})"),
                                             Field(&Received::body, R"({"idents":[]})")));
}

TEST_F(ResourceInstancesServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.resource_instances().wait_for_sync(wait)),
               std::logic_error);
}

TEST_F(ResourceInstancesServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const ResourceInstancesService instances = client.resource_instances();
  client.close();
  ResourceInstanceListOptions options;
  options.tenant = " ";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(instances.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(instances.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(instances.list_detailed(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(instances.all_detailed(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(instances.get("detailed")); }, is_closed);
}

}  // namespace
}  // namespace permit::test
