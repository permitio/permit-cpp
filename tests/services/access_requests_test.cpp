#include <permit/services/access_requests.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <vector>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::AllOf;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Property;
using testing::Throws;
using testing::ThrowsMessage;

using AccessRequestsServiceTest = ServiceTest;

constexpr const char* request_json = R"({
  "id": "r|1", "status": "pending", "type": "access_request",
  "access_request_details": {"tenant": "acme", "role": "editor", "resource": "document"},
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

TEST_F(AccessRequestsServiceTest, GetSendsEachKeyAsOneSegment) {
  server.then(200, request_json);
  const AccessRequestRead request = client.access_requests().get("c 1", "a|b", "acme", "r|1");
  EXPECT_EQ(request.details.role, "editor");
  EXPECT_EQ(server.only_request().line,
            "GET /v2/facts/p/e/access_requests/c%201/user/a%7Cb/tenant/acme/r%7C1");
}

TEST_F(AccessRequestsServiceTest, ABlankFilterSendsNothing) {
  const AccessRequestsService requests = client.access_requests();
  AccessRequestListOptions options;
  options.resource_instance = "";
  EXPECT_THROW(static_cast<void>(requests.list("c", "a", "acme", options)), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(requests.all("c", "a", "acme", options)), std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(AccessRequestsServiceTest, AllReadsToTheFirstEmptyPage) {
  server.then(200, std::string(R"({"data": [)") + request_json + "]}").then(200, R"({"data": []})");
  AccessRequestListOptions options;
  options.status = RequestStatus::pending;
  std::vector<std::string> ids;
  for (const AccessRequestListItem& request :
       client.access_requests().all("c", "a", "acme", options)) {
    ids.push_back(request.id);
  }
  EXPECT_THAT(ids, ElementsAre("r|1"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/facts/p/e/access_requests/c/user/a/tenant/acme"
            "?status=pending&page=2&per_page=100");
}

TEST_F(AccessRequestsServiceTest, ApproveWithARoleNamesTheMethodThatChangesIt) {
  AccessRequestReview review;
  review.role = "viewer";
  EXPECT_THAT([&] { client.access_requests().approve("c", "a", "acme", "r|1", review); },
              Throws<std::invalid_argument>(
                  Property(&std::invalid_argument::what,
                           AllOf(HasSubstr("approve_access_request: "),
                                 HasSubstr("ElementsService::update_access_request_reviewer")))));
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(AccessRequestsServiceTest, UpdateReviewerTakesARole) {
  server.then(200, request_json);
  AccessRequestReview review;
  review.role = "viewer";
  client.access_requests().update_reviewer("c", "a", "acme", "r|1", review);
  EXPECT_EQ(server.only_request().body, R"({"role":"viewer"})");
}

TEST_F(AccessRequestsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const AccessRequestsService requests = client.access_requests();
  client.close();
  AccessRequestListOptions options;
  options.role = " ";
  AccessRequestReview review;
  review.role = "viewer";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(requests.list("c", "a", "acme", options)); }, is_closed);
  EXPECT_THAT([&] { static_cast<void>(requests.all("c", "a", "acme", options)); }, is_closed);
  EXPECT_THAT([&] { requests.approve("c", "a", "acme", "r|1", review); }, is_closed);
}

}  // namespace
}  // namespace permit::test
