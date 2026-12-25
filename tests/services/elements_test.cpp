#include <permit/services/elements.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::AllOf;
using testing::Each;
using testing::ElementsAre;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Not;
using testing::Property;
using testing::ResultOf;
using testing::Throws;
using testing::ThrowsMessage;

using ElementsServiceTest = ServiceTest;

constexpr const char* login_json = R"({
  "redirect_url": "https://example.com/login?token=once", "token": "once",
  "element_bearer_token": "token-of-anna-0123456789", "error": null, "error_code": null,
  "extra": null
})";

constexpr const char* request_json = R"({
  "id": "r|1", "status": "pending", "type": "access_request",
  "access_request_details": {"tenant": "acme", "role": "editor", "resource": "document"},
  "organization_id": "o", "project_id": "p", "environment_id": "e",
  "created_at": "2026-01-01T00:00:00Z", "updated_at": "2026-01-01T00:00:00Z"
})";

std::string authorization_of(const Received& request) { return request.header("Authorization"); }

TEST_F(ElementsServiceTest, OnlyTheCallsOfTheUserHaveTheTokenOfTheLogin) {
  server.then(200, login_json).then(200, request_json).then(200, login_json);
  const ElementsService elements = client.elements();
  const Secret token = elements.login_as("a|b", "acme").elements_token.value_or(Secret(""));
  static_cast<void>(elements.get_access_request("c 1", token, "r|1"));
  elements.login_as("a|b", "acme");

  EXPECT_EQ(server.requests().at(0).body, R"({"tenant_id":"acme","user_id":"a|b"})");
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/elements/p/e/config/c%201/access_requests/r%7C1");
  EXPECT_THAT(server.requests(),
              ElementsAre(ResultOf(authorization_of, "Bearer permit_key_of_a_test"),
                          ResultOf(authorization_of, "Bearer token-of-anna-0123456789"),
                          ResultOf(authorization_of, "Bearer permit_key_of_a_test")));
}

TEST_F(ElementsServiceTest, ARefusedLoginReturnsItsError) {
  server.then(200, R"({"redirect_url": "https://example.com/error", "error": "no such user",
                       "error_code": 404, "token": null, "element_bearer_token": null})");
  const ElementsLogin login = client.elements().login_as("nobody", "acme");
  EXPECT_EQ(login.error, "no such user");
  EXPECT_EQ(login.error_code, 404);
  EXPECT_EQ(login.elements_token, std::nullopt);
}

// The loop runs after the arguments of the call are gone.
TEST_F(ElementsServiceTest, AllAccessRequestsKeepsTheTokenForEachPage) {
  server.then(200, std::string(R"({"data": [)") + request_json + "]}").then(200, R"({"data": []})");
  const auto start = [this] {
    const std::string config = "a key of a configuration";
    const Secret token("token-of-anna-0123456789");
    return client.elements().all_access_requests(config, token);
  };
  const Paged<AccessRequestListItem> requests = start();
  std::vector<std::string> ids;
  for (const AccessRequestListItem& request : requests) ids.push_back(request.id);
  EXPECT_THAT(ids, ElementsAre("r|1"));
  EXPECT_EQ(server.requests().at(1).line,
            "GET /v2/elements/p/e/config/a%20key%20of%20a%20configuration/access_requests"
            "?page=2&per_page=100");
  EXPECT_THAT(server.requests(),
              Each(ResultOf(authorization_of, "Bearer token-of-anna-0123456789")));
}

TEST_F(ElementsServiceTest, ABlankFilterSendsNothing) {
  const ElementsService elements = client.elements();
  const Secret token("token-of-anna-0123456789");
  ElementsAccessRequestListOptions requests;
  requests.tenant = "";
  OperationApprovalListOptions approvals;
  approvals.resource_instance = " ";
  EXPECT_THROW(static_cast<void>(elements.list_access_requests("c", token, requests)),
               std::invalid_argument);
  EXPECT_THROW(static_cast<void>(elements.all_access_requests("c", token, requests)),
               std::invalid_argument);
  EXPECT_THROW(static_cast<void>(elements.list_operation_approvals("c", token, approvals)),
               std::invalid_argument);
  EXPECT_THAT(server.requests(), IsEmpty());
}

TEST_F(ElementsServiceTest, ApproveWithARoleNamesTheMethodThatChangesIt) {
  const Secret token("token-of-anna-0123456789");
  AccessRequestReview review;
  review.role = "viewer";
  EXPECT_THAT([&] { client.elements().approve_access_request("c", token, "r|1", review); },
              Throws<std::invalid_argument>(
                  Property(&std::invalid_argument::what,
                           AllOf(HasSubstr("approve_elements_access_request: "),
                                 HasSubstr("ElementsService::update_access_request_reviewer")))));
  EXPECT_THAT(server.requests(), IsEmpty());
}

// The server can send the token back in an error, and in a page that is no JSON.
TEST_F(ElementsServiceTest, NoErrorShowsTheTokenOfTheUser) {
  const Secret token("token-of-anna-0123456789");
  server.then(403, R"({"message": "Bad token )" + token.reveal() + R"("})")
      .then(200, "<html>" + token.reveal() + "</html>");
  const auto hides_the_token = Throws<Error>(Property(&Error::what, Not(HasSubstr("0123456789"))));
  const ElementsService elements = client.elements();
  EXPECT_THAT([&] { static_cast<void>(elements.get_operation_approval("c", token, "o")); },
              hides_the_token);
  EXPECT_THAT([&] { static_cast<void>(elements.get_operation_approval("c", token, "o")); },
              hides_the_token);
}

TEST_F(ElementsServiceTest, AClosedClientDoesNotLookAtTheArguments) {
  const ElementsService elements = client.elements();
  client.close();
  const Secret token("token-of-anna-0123456789");
  ElementsAccessRequestListOptions requests;
  requests.role = " ";
  OperationApprovalListOptions approvals;
  approvals.resource = " ";
  AccessRequestReview review;
  review.role = "viewer";
  const auto is_closed = ThrowsMessage<std::logic_error>("the client is closed");
  EXPECT_THAT([&] { static_cast<void>(elements.list_access_requests("c", token, requests)); },
              is_closed);
  EXPECT_THAT([&] { static_cast<void>(elements.all_access_requests("c", token, requests)); },
              is_closed);
  EXPECT_THAT([&] { static_cast<void>(elements.list_operation_approvals("c", token, approvals)); },
              is_closed);
  EXPECT_THAT([&] { elements.approve_access_request("c", token, "r|1", review); }, is_closed);
}

}  // namespace
}  // namespace permit::test
