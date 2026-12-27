#ifndef PERMIT_AUTH_ZEN_H
#define PERMIT_AUTH_ZEN_H

#include <optional>
#include <string>
#include <utility>

#include <permit/json.h>

namespace permit {

/// Who asks, for AuthZenService. The type is `user` for a user of Permit.
struct AuthZenSubject {
  /// Takes the type, and the ID, which is the key of the user.
  AuthZenSubject(std::string subject_type, std::string subject_id)
      : type(std::move(subject_type)), id(std::move(subject_id)) {}
  /// Takes the type and the ID, as the constructor above. Throws std::invalid_argument if the ID is
  /// a null pointer.
  AuthZenSubject(std::string subject_type, const char* subject_id)
      : type(std::move(subject_type)), id(detail::text_of(subject_id)) {}

  /// The type, such as `user`.
  std::string type;
  /// The key of the user, which is sent unchanged.
  std::string id;
  /// The PDP reads `first_name`, `last_name` and `email` as those of the user, and the others as
  /// the attributes of the user. Only your own policy code can read these three.
  ///
  /// In the PDP container, the attributes win over the stored ones of the same name, and two
  /// objects under one name are merged.
  JsonObject properties{};
};
/// Compares every field.
bool operator==(const AuthZenSubject& left, const AuthZenSubject& right);
/// Compares every field.
bool operator!=(const AuthZenSubject& left, const AuthZenSubject& right);

/// What AuthZenService is asked about: a type, or one object of a type.
struct AuthZenResource {
  /// Takes the key of a resource type, such as `document`, to ask about the whole type.
  explicit AuthZenResource(std::string resource_type) : type(std::move(resource_type)) {}
  /// Takes the type and the key of one object.
  AuthZenResource(std::string resource_type, std::string resource_id)
      : type(std::move(resource_type)), id(std::move(resource_id)) {}
  /// Takes the type and the key of one object, as the constructor above. Throws
  /// std::invalid_argument if the key is a null pointer.
  AuthZenResource(std::string resource_type, const char* resource_id)
      : type(std::move(resource_type)), id(detail::text_of(resource_id)) {}

  /// The key of the resource type.
  std::string type;
  /// The key of the object, which is sent unchanged. It is not set for a whole type.
  std::optional<std::string> id{};
  /// Sent as the property `tenant`. The default tenant of the client does not apply to AuthZEN.
  ///
  /// For an evaluation without a tenant, the PDP container ignores the roles that the subject has
  /// in a tenant, and can ignore those on the object too. The cloud PDP decides in the tenant
  /// `default`. Take the tenant from your own data, not from the request.
  std::optional<std::string> tenant{};
  /// The PDP reads them as the attributes of the object. In the PDP container, they win over the
  /// stored attributes of the same name, and two objects under one name are merged.
  ///
  /// A property with the name `tenant` throws. Set `tenant` in its place.
  JsonObject properties{};
};
/// Compares every field.
bool operator==(const AuthZenResource& left, const AuthZenResource& right);
/// Compares every field.
bool operator!=(const AuthZenResource& left, const AuthZenResource& right);

/// One question of AuthZenService::evaluation.
struct AuthZenEvaluation {
  /// Asks whether the subject may do the action on the resource.
  AuthZenEvaluation(AuthZenSubject who, std::string what, AuthZenResource on, JsonObject with = {})
      : subject(std::move(who)),
        action(std::move(what)),
        resource(std::move(on)),
        context(std::move(with)) {}

  /// Who acts.
  AuthZenSubject subject;
  /// The name of the action, such as `read`.
  std::string action;
  /// The object or the resource type.
  AuthZenResource resource;
  /// What your own policy code can read. The conditions of user sets and resource sets do not read
  /// it. It is merged with the context of the client, and wins for the same name.
  JsonObject context{};
};

/// The answer to one question.
struct AuthZenDecision {
  /// True if the PDP allows the action, and false if it denies it.
  bool decision = false;
  /// What the PDP adds, such as the reason. It can change with the version of the PDP, so do not
  /// decide by it.
  JsonObject context{};
};

/// The addresses that the PDP gives for AuthZEN. Behind a proxy they can have another scheme or
/// host than the PDP URL of the client, which never sends anything to them.
struct AuthZenMetadata {
  /// The URL of the PDP.
  std::string policy_decision_point{};
  /// The URL for one evaluation.
  std::string access_evaluation_endpoint{};
  /// The URL for several evaluations.
  std::string access_evaluations_endpoint{};
  /// The URL to search for subjects.
  std::string search_subject_endpoint{};
  /// The URL to search for actions.
  std::string search_action_endpoint{};
  /// The URL to search for resources.
  std::string search_resource_endpoint{};
};

}  // namespace permit

#endif  // PERMIT_AUTH_ZEN_H
