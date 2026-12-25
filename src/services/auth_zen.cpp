#include <permit/services/auth_zen.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <set>
#include <stdexcept>

#include "checks/decisions.h"
#include "client/caller.h"
#include "generated/routes.h"
#include "json/text.h"

namespace permit {
namespace {

using detail::Call;
using detail::InvalidReply;
using detail::ObjectReader;
using detail::require_text;
namespace routes = detail::routes;

/// AuthZEN has no field for the tenant, so the PDP reads it from this property of a resource.
constexpr const char* tenant_property = "tenant";

/// An action in a reply of the PDP.
struct Action {
  std::string name;
};

}  // namespace

namespace detail {

template <>
struct Codec<Action> {
  static Action read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, "AuthZenAction");
    Action action;
    in.required("name", action.name);
    return action;
  }
};
template <>
struct Codec<AuthZenDecision> {
  static AuthZenDecision read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, "AuthZenDecision");
    AuthZenDecision decision;
    in.required("decision", decision.decision);
    in.defaulted("context", decision.context);
    return decision;
  }
};
template <>
struct Codec<AuthZenMetadata> {
  static AuthZenMetadata read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, "AuthZenMetadata");
    AuthZenMetadata metadata;
    in.required("policy_decision_point", metadata.policy_decision_point);
    in.required("access_evaluation_endpoint", metadata.access_evaluation_endpoint);
    in.required("access_evaluations_endpoint", metadata.access_evaluations_endpoint);
    in.required("search_subject_endpoint", metadata.search_subject_endpoint);
    in.required("search_action_endpoint", metadata.search_action_endpoint);
    in.required("search_resource_endpoint", metadata.search_resource_endpoint);
    return metadata;
  }
};
template <>
struct Codec<AuthZenSubject> {
  static AuthZenSubject read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, "AuthZenSubject");
    AuthZenSubject subject("", "");
    in.required("type", subject.type);
    in.required("id", subject.id);
    in.defaulted("properties", subject.properties);
    return subject;
  }
};
/// Reads a result of a search, which is always one object.
template <>
struct Codec<AuthZenResource> {
  static AuthZenResource read(const Json& json, const Where& /*where*/) {
    const ObjectReader in(json, "AuthZenResource");
    std::string type;
    std::string id;
    in.required("type", type);
    in.required("id", id);
    AuthZenResource resource(std::move(type), std::move(id));
    in.defaulted("properties", resource.properties);
    // An evaluation would take a stored attribute of this name for the tenant to decide in.
    resource.properties.erase(tenant_property);
    return resource;
  }
};

}  // namespace detail

namespace {

// Requests. Each function throws std::invalid_argument for a value that cannot be sent.

JsonObject write(std::string_view operation, const AuthZenSubject& subject) {
  require_text(operation, "subject.type", subject.type);
  require_text(operation, "subject.id", subject.id);
  JsonObject body{{"type", subject.type}, {"id", subject.id}};
  if (!subject.properties.empty()) body.emplace("properties", subject.properties);
  return body;
}

JsonObject write_action(std::string_view operation, std::string_view action) {
  require_text(operation, "action", action);
  return {{"name", action}};
}

JsonObject write(std::string_view operation, const AuthZenResource& resource) {
  detail::require_resource_type(operation, resource.type);
  JsonObject body{{"type", resource.type}};
  if (resource.id) {
    require_text(operation, "resource.id", *resource.id);
    body.emplace("id", *resource.id);
  }
  JsonObject properties = resource.properties;
  if (properties.count(tenant_property) != 0) {
    throw std::invalid_argument(std::string(operation).append(
        ": resource.properties has the name tenant. Set AuthZenResource::tenant in its place"));
  }
  if (resource.tenant) {
    require_text(operation, "resource.tenant", *resource.tenant);
    properties.emplace(tenant_property, *resource.tenant);
  }
  if (!properties.empty()) body.emplace("properties", std::move(properties));
  return body;
}

JsonObject write(std::string_view operation, const AuthZenEvaluation& evaluation,
                 const JsonObject& context_of_client) {
  JsonObject body{{"subject", write(operation, evaluation.subject)},
                  {"action", write_action(operation, evaluation.action)},
                  {"resource", write(operation, evaluation.resource)}};
  detail::add_context(body, context_of_client, evaluation.context);
  return body;
}

// Replies

std::vector<AuthZenDecision> read_decisions(const Json& json, std::size_t questions) {
  const ObjectReader in(json, "AuthZenDecisions");
  std::vector<AuthZenDecision> decisions;
  in.required("evaluations", decisions);
  if (decisions.size() != questions) {
    throw InvalidReply("the reply has " + std::to_string(decisions.size()) + " decisions for " +
                       std::to_string(questions) + " questions");
  }
  return decisions;
}

/// One page of a search.
template <class T>
struct Results {
  std::vector<T> items{};
  /// Empty on the last page, as in AuthZEN.
  std::string next_token{};
};

/// Reads a page. `tokens` has those of the earlier pages: one that comes again would make the
/// search endless.
template <class T>
Results<T> read_results(const Json& json, std::set<std::string>& tokens) {
  const ObjectReader in(json, "AuthZenResults");
  Results<T> results;
  in.required("results", results.items);
  std::optional<Json> page;
  in.optional("page", page);
  if (page) ObjectReader(*page, "AuthZenPage").defaulted("next_token", results.next_token);
  if (!results.next_token.empty() && !tokens.insert(results.next_token).second) {
    throw InvalidReply("the reply names a next page that it named before");
  }
  return results;
}

/// Reads all pages of a search within one time limit.
template <class T>
std::vector<T> search(const detail::Caller& api, const detail::Route& route, JsonObject question) {
  Call call = Call::to_pdp(route);
  call.body = question;
  const detail::Deadline deadline = api.deadline(call);
  detail::Reply reply = api.send(call, deadline);
  std::vector<T> found;
  std::set<std::string> tokens;
  while (true) {
    Results<T> page = api.decode_with(
        call, reply, [&tokens](const Json& json) { return read_results<T>(json, tokens); });
    std::move(page.items.begin(), page.items.end(), std::back_inserter(found));
    if (page.next_token.empty()) return found;
    question.insert_or_assign("page", JsonObject{{"next_token", std::move(page.next_token)}});
    call.body = question;
    reply = api.send_next(call, deadline);
  }
}

}  // namespace

AuthZenDecision AuthZenService::evaluation(const AuthZenEvaluation& evaluation) const {
  api_->require_open();
  Call call = Call::to_pdp(routes::authzen_evaluation);
  call.body = write(call.route.operation, evaluation, context_);
  return api_->read<AuthZenDecision>(call);
}

std::vector<AuthZenDecision> AuthZenService::evaluations(
    const std::vector<AuthZenEvaluation>& evaluations) const {
  api_->require_open();
  if (evaluations.empty()) return {};
  Call call = Call::to_pdp(routes::authzen_evaluations);
  JsonArray questions;
  questions.reserve(evaluations.size());
  for (const AuthZenEvaluation& evaluation : evaluations) {
    questions.emplace_back(write(call.route.operation, evaluation, context_));
  }
  call.body = JsonObject{{"evaluations", std::move(questions)}};
  const detail::Reply reply = api_->send(call, api_->deadline(call));
  return api_->decode_with(call, reply, [&evaluations](const Json& json) {
    return read_decisions(json, evaluations.size());
  });
}

AuthZenMetadata AuthZenService::metadata() const {
  return api_->read<AuthZenMetadata>(Call::to_pdp(routes::authzen_metadata));
}

std::vector<std::string> AuthZenService::search_actions(const AuthZenSubject& subject,
                                                        const AuthZenResource& resource,
                                                        const JsonObject& context) const {
  api_->require_open();
  const detail::Route& route = routes::authzen_search_actions;
  JsonObject question{{"subject", write(route.operation, subject)},
                      {"resource", write(route.operation, resource)}};
  detail::add_context(question, context_, context);
  std::vector<std::string> names;
  for (Action& action : search<Action>(*api_, route, std::move(question))) {
    names.push_back(std::move(action.name));
  }
  return names;
}

std::vector<AuthZenResource> AuthZenService::search_resources(const AuthZenSubject& subject,
                                                              std::string_view action,
                                                              std::string_view resource_type,
                                                              const JsonObject& context) const {
  api_->require_open();
  const detail::Route& route = routes::authzen_search_resources;
  detail::require_resource_type(route.operation, resource_type);
  JsonObject question{{"subject", write(route.operation, subject)},
                      {"action", write_action(route.operation, action)},
                      {"resource", JsonObject{{"type", resource_type}}}};
  detail::add_context(question, context_, context);
  return search<AuthZenResource>(*api_, route, std::move(question));
}

std::vector<AuthZenSubject> AuthZenService::search_subjects(std::string_view subject_type,
                                                            std::string_view action,
                                                            const AuthZenResource& resource,
                                                            const JsonObject& context) const {
  api_->require_open();
  const detail::Route& route = routes::authzen_search_subjects;
  require_text(route.operation, "subject.type", subject_type);
  JsonObject question{{"subject", JsonObject{{"type", subject_type}}},
                      {"action", write_action(route.operation, action)},
                      {"resource", write(route.operation, resource)}};
  detail::add_context(question, context_, context);
  return search<AuthZenSubject>(*api_, route, std::move(question));
}

}  // namespace permit
