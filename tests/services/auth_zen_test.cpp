// The rows of docs/decisions.md for AuthZEN.
#include <permit/services/auth_zen.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <chrono>
#include <functional>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <permit/errors.h>

#include "support/service_test.h"

namespace permit::test {
namespace {

using testing::AllOf;
using testing::ElementsAre;
using testing::Field;
using testing::HasSubstr;
using testing::IsEmpty;
using testing::Pair;
using testing::SizeIs;
using testing::ThrowsMessage;

using Ask = void (*)(const Client& client);

const AuthZenSubject& john() {
  static const AuthZenSubject subject("user", "john");
  return subject;
}
const AuthZenResource& document() {
  static const AuthZenResource type("document");
  return type;
}
AuthZenResource budget() {
  AuthZenResource resource("document", "budget");
  resource.tenant = "acme";
  return resource;
}

void evaluation(const Client& client) {
  static_cast<void>(client.auth_zen().evaluation({john(), "read", document()}));
}
void evaluations(const Client& client) {
  static_cast<void>(
      client.auth_zen().evaluations({{john(), "read", document()}, {john(), "write", document()}}));
}
void metadata(const Client& client) { static_cast<void>(client.auth_zen().metadata()); }
void search_actions(const Client& client) {
  static_cast<void>(client.auth_zen().search_actions(john(), document()));
}
void search_resources(const Client& client) {
  static_cast<void>(client.auth_zen().search_resources(john(), "read", "document"));
}
void search_subjects(const Client& client) {
  static_cast<void>(client.auth_zen().search_subjects("user", "read", document()));
}

class AuthZenServiceTest : public ServiceTest {
 protected:
  /// Fails unless the call throws for each of these replies with status 200.
  void expect_refused(Ask ask, std::initializer_list<const char*> replies) {
    for (const char* const reply : replies) {
      SCOPED_TRACE(reply);
      server.then(200, reply);
      EXPECT_THROW(ask(client), UnexpectedResponseError);
    }
  }
  /// Fails unless the call throws this error, and sends nothing.
  void expect_invalid(const std::function<void()>& call, const std::string& message) const {
    EXPECT_THAT(call, ThrowsMessage<std::invalid_argument>(message));
    EXPECT_THAT(server.requests(), IsEmpty());
  }
};

// One evaluation

TEST_F(AuthZenServiceTest, OnlyTheFieldDecisionDecides) {
  server.then(200, R"({"decision": true, "result": false, "context": null})")
      .then(200, R"({"decision": false, "allow": true, "context": {"reason": "none"}})");
  const AuthZenService service = client.auth_zen();
  const AuthZenDecision allowed = service.evaluation({john(), "read", budget()});
  EXPECT_TRUE(allowed.decision);
  EXPECT_THAT(allowed.context, IsEmpty());
  const AuthZenDecision denied = service.evaluation({john(), "read", budget()});
  EXPECT_FALSE(denied.decision);
  EXPECT_THAT(denied.context, ElementsAre(Pair("reason", Json("none"))));
}

TEST_F(AuthZenServiceTest, AnotherValueIsNoDecision) {
  expect_refused(evaluation,
                 {"{}", R"({"decision": null})", R"({"decision": "true"})", R"({"decision": 1})",
                  R"({"decision": {}})", R"({"allow": true})", R"({"result": {"decision": true}})",
                  R"({"Decision": true})", R"({"decision": true, "decision": true})", "true"});
}

TEST_F(AuthZenServiceTest, AnEvaluationSendsEveryField) {
  server.then(200, R"({"decision": true})");
  AuthZenSubject subject("user", "john");
  subject.properties = {{"level", 3}};
  AuthZenResource resource = budget();
  resource.properties = {{"size", 1}};
  static_cast<void>(client.auth_zen().evaluation({subject, "read", resource, {{"a", nullptr}}}));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /access/v1/evaluation");
  EXPECT_EQ(sent.body, R"({"action":{"name":"read"},"context":{"a":null},)"
                       R"("resource":{"id":"budget","properties":{"size":1,"tenant":"acme"},)"
                       R"("type":"document"},)"
                       R"("subject":{"id":"john","properties":{"level":3},"type":"user"}})");
}

TEST_F(AuthZenServiceTest, AnEvaluationLeavesOutWhatIsNotSet) {
  server.then(200, R"({"decision": true})");
  static_cast<void>(client.auth_zen().evaluation({{"user", "john"}, "read", document()}));
  // The default tenant of the client is not there.
  EXPECT_EQ(server.only_request().body,
            R"({"action":{"name":"read"},"resource":{"type":"document"},)"
            R"("subject":{"id":"john","type":"user"}})");
  EXPECT_EQ(server.only_request().header("X-Tenant-ID"), "");
}

// Several evaluations

TEST_F(AuthZenServiceTest, EvaluationsKeepTheirOrder) {
  server.then(200, R"({"evaluations": [{"decision": false}, {"decision": true}]})");
  EXPECT_THAT(client.auth_zen().evaluations(
                  {{john(), "read", document()}, {john(), "write", document(), {{"a", 1}}}}),
              ElementsAre(Field(&AuthZenDecision::decision, false),
                          Field(&AuthZenDecision::decision, true)));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /access/v1/evaluations");
  EXPECT_EQ(sent.body,
            R"({"evaluations":[{"action":{"name":"read"},"resource":{"type":"document"},)"
            R"("subject":{"id":"john","type":"user"}},)"
            R"({"action":{"name":"write"},"context":{"a":1},"resource":{"type":"document"},)"
            R"("subject":{"id":"john","type":"user"}}]})");
}

TEST_F(AuthZenServiceTest, EachQuestionNeedsOneDecision) {
  expect_refused(
      evaluations,
      {"{}", R"({"evaluations": []})", R"({"evaluations": [{"decision": true}]})",
       R"({"evaluations": [{"decision": true}, {"decision": true}, {"decision": true}]})",
       R"({"evaluations": [{"decision": true}, {"decision": "true"}]})",
       R"({"evaluations": [{"decision": true}, null]})", R"({"evaluations": null})",
       R"([{"decision": true}, {"decision": true}])", R"({"decision": true})"});
  server.then(200, R"({"evaluations": [{"decision": true}]})");
  EXPECT_THAT([&] { evaluations(client); }, ThrowsMessage<UnexpectedResponseError>(HasSubstr(
                                                "the reply has 1 decisions for 2 questions")));
}

TEST_F(AuthZenServiceTest, NoQuestionsSendNothing) {
  EXPECT_THAT(client.auth_zen().evaluations({}), IsEmpty());
  EXPECT_THAT(server.requests(), IsEmpty());
  client.close();
  EXPECT_THAT([&] { static_cast<void>(client.auth_zen().evaluations({})); },
              ThrowsMessage<std::logic_error>("the client is closed"));
}

// Metadata

TEST_F(AuthZenServiceTest, MetadataHasTheAddresses) {
  server.then(200, R"({"policy_decision_point": "p", "access_evaluation_endpoint": "e",
      "access_evaluations_endpoint": "es", "search_subject_endpoint": "s",
      "search_action_endpoint": "a", "search_resource_endpoint": "r"})");
  const AuthZenMetadata found = client.auth_zen().metadata();
  EXPECT_EQ(found.policy_decision_point, "p");
  EXPECT_EQ(found.access_evaluation_endpoint, "e");
  EXPECT_EQ(found.access_evaluations_endpoint, "es");
  EXPECT_EQ(found.search_subject_endpoint, "s");
  EXPECT_EQ(found.search_action_endpoint, "a");
  EXPECT_EQ(found.search_resource_endpoint, "r");
  EXPECT_EQ(server.only_request().line, "GET /.well-known/authzen-configuration");
}

TEST_F(AuthZenServiceTest, MetadataNeedsEveryAddress) {
  expect_refused(metadata, {"{}", "[]", R"({"policy_decision_point": "p"})"});
}

// Searches

TEST_F(AuthZenServiceTest, SearchSubjectsReadsEveryPage) {
  server
      .then(200, R"({"results": [{"type": "user", "id": "ann", "properties": {"level": 3}}],
                     "page": {"next_token": "t 1"}})")
      .then(200, R"({"results": [], "page": {"next_token": "t 2"}})")
      .then(200, R"({"results": [{"type": "user", "id": "bob", "properties": null}],
                     "page": {"next_token": ""}})");
  AuthZenSubject ann("user", "ann");
  ann.properties = {{"level", 3}};
  EXPECT_THAT(client.auth_zen().search_subjects("user", "read", budget(), {{"a", 1}}),
              ElementsAre(ann, AuthZenSubject("user", "bob")));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(3));
  const std::string start = R"({"action":{"name":"read"},"context":{"a":1},)";
  const std::string end = R"("resource":{"id":"budget","properties":{"tenant":"acme"},)"
                          R"("type":"document"},"subject":{"type":"user"}})";
  EXPECT_EQ(sent.at(0).line, "POST /access/v1/search/subject");
  EXPECT_EQ(sent.at(0).body, start + end);
  EXPECT_EQ(sent.at(1).line, sent.at(0).line);
  EXPECT_EQ(sent.at(1).body, start + R"("page":{"next_token":"t 1"},)" + end);
  EXPECT_EQ(sent.at(2).body, start + R"("page":{"next_token":"t 2"},)" + end);
}

TEST_F(AuthZenServiceTest, SearchResourcesLeavesOutAPropertyTenant) {
  server.then(200, R"({"results": [{"type": "document", "id": "a",
      "properties": {"tenant": "globex", "Tenant": "b", "size": 1}}], "page": null})");
  AuthZenResource found("document", "a");
  found.properties = {{"Tenant", "b"}, {"size", 1}};
  EXPECT_THAT(client.auth_zen().search_resources(john(), "read", "document", {{"a", 1}}),
              ElementsAre(found));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /access/v1/search/resource");
  EXPECT_EQ(sent.body, R"({"action":{"name":"read"},"context":{"a":1},)"
                       R"("resource":{"type":"document"},"subject":{"id":"john","type":"user"}})");
}

TEST_F(AuthZenServiceTest, SearchActionsReturnsTheNames) {
  server.then(200, R"({"results": [{"name": "document:read"}, {"name": "document:write"}],
                       "page": {}})");
  EXPECT_THAT(client.auth_zen().search_actions(john(), document()),
              ElementsAre("document:read", "document:write"));
  const Received sent = server.only_request();
  EXPECT_EQ(sent.line, "POST /access/v1/search/action");
  EXPECT_EQ(sent.body, R"({"resource":{"type":"document"},"subject":{"id":"john","type":"user"}})");
}

TEST_F(AuthZenServiceTest, OneBadResultFailsTheSearch) {
  for (const Ask ask : {search_actions, search_resources, search_subjects}) {
    expect_refused(
        ask, {"{}", "[]", R"({"results": null})", R"({"results": {}})", R"({"results": [null]})",
              R"({"results": [{}]})", R"({"results": [{"type": "user"}]})",
              R"({"results": [{"id": "john"}]})", R"({"results": [], "page": []})",
              R"({"results": [], "page": {"next_token": 1}})"});
  }
}

TEST_F(AuthZenServiceTest, ATokenThatCameBeforeThrows) {
  const char* const first = R"({"results": [], "page": {"next_token": "1"}})";
  const char* const second = R"({"results": [], "page": {"next_token": "2"}})";
  for (const Ask ask : {search_actions, search_resources, search_subjects}) {
    server.then(200, first).then(200, second).then(200, first);
    EXPECT_THAT([&] { ask(client); }, ThrowsMessage<UnexpectedResponseError>(HasSubstr(
                                          "the reply names a next page that it named before")));
  }
  EXPECT_THAT(server.requests(), SizeIs(9));
}

TEST_F(AuthZenServiceTest, AnErrorOnALaterPageFailsTheSearch) {
  const char* const first = R"({"results": [], "page": {"next_token": "1"}})";
  for (const Ask ask : {search_actions, search_resources, search_subjects}) {
    server.then(200, first).then(403);
    EXPECT_THROW(ask(client), ForbiddenError);
  }
}

TEST_F(AuthZenServiceTest, AllPagesShareOneTimeout) {
  ClientOptions own = options(server);
  own.timeout = std::chrono::milliseconds(200);
  // Makes each page take 50 ms.
  own.logger = [](LogLevel, std::string_view) {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  };
  for (int page = 0; page < 20; ++page) {
    server.then(200,
                R"({"results": [], "page": {"next_token": ")" + std::to_string(page) + R"("}})");
  }
  server.then(200, R"({"results": []})");
  EXPECT_THROW(search_actions(Client(own)), TimeoutError);
}

TEST_F(AuthZenServiceTest, ACloseBetweenTwoPagesEndsTheSearch) {
  ClientOptions own = options(server);
  std::function<void()> after_a_page;
  own.logger = [&after_a_page](LogLevel, std::string_view) { after_a_page(); };
  const Client closing(own);
  after_a_page = [&closing] { closing.close(); };
  server.then(200, R"({"results": [], "page": {"next_token": "1"}})");
  EXPECT_THROW(search_actions(closing), ConnectionError);
}

// Every call

TEST_F(AuthZenServiceTest, EveryCallSendsTheContextOfTheClient) {
  ClientOptions own = options(server);
  own.context = {{"region", "eu"}, {"o", JsonObject{{"x", 1}}}};
  const AuthZenService service = Client(own).auth_zen();
  const JsonObject more{{"o", JsonObject{{"y", 2}}}};
  server.then(200, R"({"decision": true})")
      .then(200, R"({"evaluations": [{"decision": true}]})")
      .then(200, R"({"results": []})")
      .then(200, R"({"results": []})")
      .then(200, R"({"results": []})");
  static_cast<void>(service.evaluation({john(), "read", document(), more}));
  static_cast<void>(service.evaluations({{john(), "read", document(), more}}));
  static_cast<void>(service.search_actions(john(), document(), more));
  static_cast<void>(service.search_resources(john(), "read", "document", more));
  static_cast<void>(service.search_subjects("user", "read", document(), more));
  const std::vector<Received> sent = server.requests();
  ASSERT_THAT(sent, SizeIs(5));
  for (const Received& each : sent) {
    EXPECT_THAT(each.body, HasSubstr(R"("context":{"o":{"x":1,"y":2},"region":"eu"})"));
  }
}

TEST_F(AuthZenServiceTest, ABodyThatIsNoReplyThrows) {
  for (const Ask ask :
       {evaluation, evaluations, metadata, search_actions, search_resources, search_subjects}) {
    expect_refused(ask, {"", "null", "<html>OK</html>", R"({"decision": true)",
                         R"({"decision": true}x)", R"({"results": []}{"results": []})"});
  }
}

TEST_F(AuthZenServiceTest, AStatusThatIsNoAnswerThrows) {
  for (const Ask ask :
       {evaluation, evaluations, metadata, search_actions, search_resources, search_subjects}) {
    server.then(401).then(403).then(404, "").then(422);
    EXPECT_THROW(ask(client), UnauthorizedError);
    EXPECT_THROW(ask(client), ForbiddenError);
    EXPECT_THROW(ask(client), NotFoundError);
    EXPECT_THROW(ask(client), ValidationError);
  }
}

TEST_F(AuthZenServiceTest, AFailureThatCanEndIsSentAgain) {
  const std::vector<std::pair<Ask, const char*>> calls{
      {evaluation, R"({"decision": true})"},
      {evaluations, R"({"evaluations": [{"decision": true}, {"decision": true}]})"},
      {search_actions, R"({"results": []})"},
      {search_resources, R"({"results": []})"},
      {search_subjects, R"({"results": []})"}};
  for (const auto& [ask, reply] : calls) {
    server.then(429).then(503).then_drop().then(200, reply);
    ask(client);
  }
  EXPECT_THAT(server.requests(), SizeIs(20));
}

TEST_F(AuthZenServiceTest, AClosedClientSendsNothing) {
  client.close();
  for (const Ask ask :
       {evaluation, evaluations, metadata, search_actions, search_resources, search_subjects}) {
    EXPECT_THAT([&] { ask(client); }, ThrowsMessage<std::logic_error>("the client is closed"));
  }
  // Also before it looks at the arguments.
  EXPECT_THAT([&] { static_cast<void>(client.auth_zen().search_subjects("", "", document())); },
              ThrowsMessage<std::logic_error>("the client is closed"));
  EXPECT_THAT(server.requests(), IsEmpty());
}

// Refused values

TEST_F(AuthZenServiceTest, ABlankValueIsRefused) {
  const AuthZenService service = client.auth_zen();
  const auto ask = [&service](const AuthZenEvaluation& question) {
    return [&service, question] { static_cast<void>(service.evaluation(question)); };
  };
  AuthZenResource in_no_tenant("document");
  in_no_tenant.tenant = " ";
  expect_invalid(ask({{"", "john"}, "read", document()}),
                 "authzen_evaluation: subject.type is blank");
  expect_invalid(ask({{"user", " "}, "read", document()}),
                 "authzen_evaluation: subject.id is blank");
  expect_invalid(ask({john(), "\t", document()}), "authzen_evaluation: action is blank");
  expect_invalid(ask({john(), "read", AuthZenResource("")}),
                 "authzen_evaluation: resource.type is blank");
  expect_invalid(ask({john(), "read", {"document", ""}}),
                 "authzen_evaluation: resource.id is blank");
  expect_invalid(ask({john(), "read", in_no_tenant}),
                 "authzen_evaluation: resource.tenant is blank");
  expect_invalid(
      [&] {
        static_cast<void>(
            service.evaluations({{john(), "read", document()}, {john(), " ", document()}}));
      },
      "authzen_evaluations: action is blank");
}

TEST_F(AuthZenServiceTest, ASearchRefusesABlankValue) {
  const AuthZenService service = client.auth_zen();
  expect_invalid([&] { static_cast<void>(service.search_actions({"user", ""}, document())); },
                 "authzen_search_actions: subject.id is blank");
  expect_invalid([&] { static_cast<void>(service.search_actions(john(), {"document", " "})); },
                 "authzen_search_actions: resource.id is blank");
  expect_invalid([&] { static_cast<void>(service.search_resources(john(), " ", "document")); },
                 "authzen_search_resources: action is blank");
  expect_invalid([&] { static_cast<void>(service.search_resources(john(), "read", " ")); },
                 "authzen_search_resources: resource.type is blank");
  expect_invalid([&] { static_cast<void>(service.search_subjects(" ", "read", document())); },
                 "authzen_search_subjects: subject.type is blank");
  expect_invalid([&] { static_cast<void>(service.search_subjects("user", " ", document())); },
                 "authzen_search_subjects: action is blank");
}

TEST_F(AuthZenServiceTest, ATypeWithAColonIsRefused) {
  const AuthZenService service = client.auth_zen();
  const std::string problem = ": resource.type has a colon, which the key of a type cannot have";
  expect_invalid(
      [&] {
        static_cast<void>(service.evaluation({john(), "read", AuthZenResource("document:a")}));
      },
      "authzen_evaluation" + problem);
  expect_invalid([&] { static_cast<void>(service.search_resources(john(), "read", "document:a")); },
                 "authzen_search_resources" + problem);
}

TEST_F(AuthZenServiceTest, APropertyTenantIsRefused) {
  AuthZenResource resource("document", "budget");
  resource.properties = {{"tenant", "acme"}};
  const std::string problem =
      ": resource.properties has the name tenant. Set AuthZenResource::tenant in its place";
  const AuthZenService service = client.auth_zen();
  expect_invalid([&] { static_cast<void>(service.evaluation({john(), "read", resource})); },
                 "authzen_evaluation" + problem);
  expect_invalid([&] { static_cast<void>(service.search_subjects("user", "read", resource)); },
                 "authzen_search_subjects" + problem);
  expect_invalid([&] { static_cast<void>(service.search_actions(john(), resource)); },
                 "authzen_search_actions" + problem);
}

TEST_F(AuthZenServiceTest, ATextThatIsNotUtf8IsRefused) {
  expect_invalid(
      [&] {
        static_cast<void>(
            client.auth_zen().evaluation({john(), "read", document(), {{"a", "a\xFFz"}}}));
      },
      "authzen_evaluation: context.a is not valid UTF-8");
}

}  // namespace
}  // namespace permit::test
