#include <permit/services/resource_relations.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::ElementsAre;
using testing::Field;
using testing::IsEmpty;

using ResourceRelationsServiceTest = ServiceTest;

constexpr const char* relation_json = R"({
  "key": "parent", "name": "Parent", "subject_resource": "document", "subject_resource_id": "1",
  "object_resource": "comment", "object_resource_id": "2", "id": "3", "organization_id": "o",
  "project_id": "p", "environment_id": "e", "created_at": "2026-01-01T00:00:00Z",
  "updated_at": "2026-01-01T00:00:00Z"
})";

// Both are texts, so the compiler does not find two that are in the wrong places.
TEST_F(ResourceRelationsServiceTest, TheResourceComesBeforeTheRelation) {
  server.then(200, relation_json).then(204, "");
  const ResourceRelationsService relations = client.resource_relations();
  EXPECT_EQ(relations.get("comment", "parent").subject_resource, "document");
  relations.remove("comment", "parent");
  EXPECT_THAT(
      server.requests(),
      ElementsAre(
          Field(&Received::line, "GET /v2/schema/p/e/resources/comment/relations/parent"),
          Field(&Received::line, "DELETE /v2/schema/p/e/resources/comment/relations/parent")));
}

TEST_F(ResourceRelationsServiceTest, ABlankResourceIsRefusedWhenTheLoopStarts) {
  const ResourceRelationsService relations = client.resource_relations();
  EXPECT_THROW(static_cast<void>(relations.all(" ").begin()), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

}  // namespace
}  // namespace permit::test
