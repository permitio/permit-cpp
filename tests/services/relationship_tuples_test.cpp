#include <permit/services/relationship_tuples.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>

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

using RelationshipTuplesServiceTest = ServiceTest;

constexpr const char* tuple_json = R"({
  "subject": "folder:f1", "relation": "parent", "object": "document:doc-1", "tenant": "acme",
  "id": "1", "subject_id": "2", "relation_id": "3", "object_id": "4", "tenant_id": "5",
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

const RelationshipTupleCreate& parent_of_the_document() {
  static const RelationshipTupleCreate tuple("folder:f1", "parent", "document:doc-1");
  return tuple;
}

TEST_F(RelationshipTuplesServiceTest, AllRefusesABlankFilterBeforeTheLoop) {
  using Options = RelationshipTupleListOptions;
  const RelationshipTuplesService tuples = client.relationship_tuples();
  for (const auto filter : {&Options::object_key, &Options::object_type, &Options::relation,
                            &Options::subject, &Options::subject_type, &Options::tenant}) {
    Options options;
    options.*filter = " ";
    EXPECT_THROW(static_cast<void>(tuples.all(options)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tuples.all_detailed(options)), std::invalid_argument);
  }
  EXPECT_THAT(server.requests(), IsEmpty());
}

// The API keeps a tuple that exists already, so a second request changes nothing.
TEST_F(RelationshipTuplesServiceTest, CreateIsSentAgainAfterALostConnection) {
  server.then_drop().then(200, tuple_json);
  const RelationshipTuplesService tuples = client.relationship_tuples();
  EXPECT_EQ(tuples.create(parent_of_the_document()).object_key, "document:doc-1");
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, "POST /v2/facts/p/e/relationship_tuples"),
                          Field(&Received::line, "POST /v2/facts/p/e/relationship_tuples")));
}

TEST_F(RelationshipTuplesServiceTest, BulkCreateIsSentAgainAfterALostConnection) {
  server.then_drop().then(200);
  client.relationship_tuples().bulk_create({parent_of_the_document()});
  EXPECT_THAT(server.requests(),
              ElementsAre(Field(&Received::line, "POST /v2/facts/p/e/relationship_tuples/bulk"),
                          Field(&Received::line, "POST /v2/facts/p/e/relationship_tuples/bulk")));
}

// An empty list is a mistake of the caller, and not a call that did its work.
TEST_F(RelationshipTuplesServiceTest, TheApiRefusesABulkCallWithoutTuples) {
  const std::string refusal = R"({"detail": "No operations requested"})";
  server.then(400, refusal).then(400, refusal);
  const RelationshipTuplesService tuples = client.relationship_tuples();
  const auto is_refused = Throws<ApiError>(Property(&ApiError::status, 400));
  EXPECT_THAT([&] { tuples.bulk_create({}); }, is_refused);
  EXPECT_THAT([&] { tuples.bulk_delete({}); }, is_refused);
  EXPECT_THAT(server.requests(), ElementsAre(Field(&Received::body, R"({"operations":[]})"),
                                             Field(&Received::body, R"({"idents":[]})")));
}

TEST_F(RelationshipTuplesServiceTest, WaitsOnlyForThePdp) {
  const SyncWait wait(std::chrono::seconds(1));
  EXPECT_THROW(static_cast<void>(client.relationship_tuples().wait_for_sync(wait)),
               std::logic_error);
}

TEST_F(RelationshipTuplesServiceTest, AClosedClientDoesNotLookAtTheFilters) {
  const RelationshipTuplesService tuples = client.relationship_tuples();
  client.close();
  RelationshipTupleListOptions options;
  options.tenant = " ";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(tuples.list(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tuples.all(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tuples.list_detailed(options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(tuples.all_detailed(options)); }, is_closed);
}

}  // namespace
}  // namespace permit::test
