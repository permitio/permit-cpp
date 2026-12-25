#include <permit/services/auth_zen.h>

#include "conformance/calls.h"

namespace permit::test {
namespace {

/// AuthZEN has the name of an action in an object.
struct Action {
  std::string name;
};

/// What a search looks for: the cases have an object, and the methods take only its type.
struct Wanted {
  std::string type;
};

}  // namespace

template <>
struct Argument<Action> {
  static Action read(const nlohmann::json& json) {
    FieldsOf fields(json, "Action");
    Action action{fields.required<std::string>("name")};
    fields.finish();
    return action;
  }
};
template <>
struct Argument<Wanted> {
  static Wanted read(const nlohmann::json& json) {
    FieldsOf fields(json, "Wanted");
    Wanted wanted{fields.required<std::string>("type")};
    JsonObject properties;
    fields.plain("properties", properties);
    fields.finish();
    if (!properties.empty()) throw UsageError("a search takes only a type, without properties");
    return wanted;
  }
};
template <>
struct Argument<AuthZenSubject> {
  static AuthZenSubject read(const nlohmann::json& json) {
    FieldsOf fields(json, "AuthZenSubject");
    AuthZenSubject subject(fields.required<std::string>("type"),
                           fields.required<std::string>("id"));
    fields.plain("properties", subject.properties);
    fields.finish();
    return subject;
  }
};
template <>
struct Argument<AuthZenResource> {
  static AuthZenResource read(const nlohmann::json& json) {
    FieldsOf fields(json, "AuthZenResource");
    AuthZenResource resource(fields.required<std::string>("type"));
    fields.plain("id", resource.id);
    fields.plain("properties", resource.properties);
    fields.finish();
    // The cases have the tenant where the request has it.
    const auto tenant = resource.properties.find("tenant");
    if (tenant != resource.properties.end()) {
      resource.tenant = tenant->second.as_string();
      resource.properties.erase(tenant);
    }
    return resource;
  }
};
template <>
struct Argument<AuthZenEvaluation> {
  static AuthZenEvaluation read(const nlohmann::json& json) {
    FieldsOf fields(json, "AuthZenEvaluation");
    AuthZenEvaluation evaluation(fields.required<AuthZenSubject>("subject"),
                                 fields.required<Action>("action").name,
                                 fields.required<AuthZenResource>("resource"));
    fields.plain("context", evaluation.context);
    fields.finish();
    return evaluation;
  }
};

template <>
struct Returned<AuthZenDecision> {
  static nlohmann::json write(const AuthZenDecision& decision) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "decision", decision.decision);
    put(json, "context", decision.context);
    return json;
  }
};
template <>
struct Returned<AuthZenMetadata> {
  static nlohmann::json write(const AuthZenMetadata& metadata) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "policy_decision_point", metadata.policy_decision_point);
    put(json, "access_evaluation_endpoint", metadata.access_evaluation_endpoint);
    put(json, "access_evaluations_endpoint", metadata.access_evaluations_endpoint);
    put(json, "search_subject_endpoint", metadata.search_subject_endpoint);
    put(json, "search_action_endpoint", metadata.search_action_endpoint);
    put(json, "search_resource_endpoint", metadata.search_resource_endpoint);
    return json;
  }
};
template <>
struct Returned<AuthZenSubject> {
  static nlohmann::json write(const AuthZenSubject& subject) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "type", subject.type);
    put(json, "id", subject.id);
    put(json, "properties", subject.properties);
    return json;
  }
};
template <>
struct Returned<AuthZenResource> {
  static nlohmann::json write(const AuthZenResource& resource) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "type", resource.type);
    put(json, "id", resource.id);
    put(json, "tenant", resource.tenant);
    put(json, "properties", resource.properties);
    return json;
  }
};

namespace {

JsonObject context_of(Arguments& args) {
  JsonObject context;
  args.body("context", context);
  return context;
}

}  // namespace

void add_auth_zen(Calls& calls) {
  calls.add("authZen.evaluation", [](const Handle& handle, Arguments& args) {
    return handle.client().auth_zen().evaluation(args.body<AuthZenEvaluation>());
  });
  calls.add("authZen.evaluations", [](const Handle& handle, Arguments& args) {
    return handle.client().auth_zen().evaluations(
        args.body<std::vector<AuthZenEvaluation>>("evaluations"));
  });
  calls.add("authZen.metadata",
            [](const Handle& handle, Arguments&) { return handle.client().auth_zen().metadata(); });
  calls.add("authZen.searchActions", [](const Handle& handle, Arguments& args) {
    return handle.client().auth_zen().search_actions(args.body<AuthZenSubject>("subject"),
                                                     args.body<AuthZenResource>("resource"),
                                                     context_of(args));
  });
  calls.add("authZen.searchResources", [](const Handle& handle, Arguments& args) {
    return handle.client().auth_zen().search_resources(
        args.body<AuthZenSubject>("subject"), args.body<std::string>("action.name"),
        args.body<Wanted>("resource").type, context_of(args));
  });
  calls.add("authZen.searchSubjects", [](const Handle& handle, Arguments& args) {
    return handle.client().auth_zen().search_subjects(
        args.body<Wanted>("subject").type, args.body<std::string>("action.name"),
        args.body<AuthZenResource>("resource"), context_of(args));
  });
}

}  // namespace permit::test
