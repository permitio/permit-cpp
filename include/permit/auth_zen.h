#ifndef PERMIT_AUTH_ZEN_H
#define PERMIT_AUTH_ZEN_H

#include <optional>
#include <string>
#include <utility>

#include <permit/json.h>

namespace permit {

/// Who asks, for AuthZenService. The type is `user` for a user of Permit.
struct AuthZenSubject {
  AuthZenSubject(std::string subject_type, std::string subject_id)
      : type(std::move(subject_type)), id(std::move(subject_id)) {}

  std::string type;
  std::string id;
  JsonObject properties{};
};
bool operator==(const AuthZenSubject& left, const AuthZenSubject& right);
bool operator!=(const AuthZenSubject& left, const AuthZenSubject& right);

/// What AuthZenService is asked about: a type, or one object of a type.
struct AuthZenResource {
  explicit AuthZenResource(std::string resource_type) : type(std::move(resource_type)) {}
  AuthZenResource(std::string resource_type, std::string resource_id)
      : type(std::move(resource_type)), id(std::move(resource_id)) {}

  std::string type;
  std::optional<std::string> id{};
  /// Sent as the property `tenant`. The default tenant of the client does not apply to AuthZEN.
  std::optional<std::string> tenant{};
  /// A property with the name `tenant` throws. Set `tenant` in its place.
  JsonObject properties{};
};
bool operator==(const AuthZenResource& left, const AuthZenResource& right);
bool operator!=(const AuthZenResource& left, const AuthZenResource& right);

/// One question of AuthZenService::evaluation.
struct AuthZenEvaluation {
  AuthZenEvaluation(AuthZenSubject who, std::string what, AuthZenResource on, JsonObject with = {})
      : subject(std::move(who)),
        action(std::move(what)),
        resource(std::move(on)),
        context(std::move(with)) {}

  AuthZenSubject subject;
  std::string action;
  AuthZenResource resource;
  JsonObject context{};
};

/// The answer to one question.
struct AuthZenDecision {
  bool decision = false;
  JsonObject context{};
};

/// The addresses that the PDP gives for AuthZEN.
struct AuthZenMetadata {
  std::string policy_decision_point{};
  std::string access_evaluation_endpoint{};
  std::string access_evaluations_endpoint{};
  std::string search_subject_endpoint{};
  std::string search_action_endpoint{};
  std::string search_resource_endpoint{};
};

}  // namespace permit

#endif  // PERMIT_AUTH_ZEN_H
