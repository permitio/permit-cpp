#ifndef PERMIT_SERVICES_AUTH_ZEN_H
#define PERMIT_SERVICES_AUTH_ZEN_H

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <permit/auth_zen.h>
#include <permit/json.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The AuthZEN Authorization API of the PDP, for an application that already uses its terms.
/// Client::check and the other checks ask the same PDP.
///
/// Every request sends the context of the client. None sends its default tenant: set
/// AuthZenResource::tenant.
///
/// The searches read every page and return all results. One timeout covers all pages.
///
/// Every method throws std::invalid_argument for a value that cannot be sent, such as a blank type,
/// ID, action or tenant, a resource type with a colon, or a property of a resource that is called
/// `tenant`.
class AuthZenService {
 public:
  /// Returns whether a subject may do an action on a resource. Every failure throws, and is never a
  /// decision.
  ///
  ///     permit::AuthZenResource budget("document", "budget");
  ///     budget.tenant = "acme";
  ///     const bool allowed =
  ///         client.auth_zen().evaluation({{"user", "john"}, "read", budget}).decision;
  [[nodiscard]] AuthZenDecision evaluation(const AuthZenEvaluation& evaluation) const;

  /// Asks several questions with one request, and returns one decision for each question, in the
  /// same order. An empty list sends nothing. Each entry of `evaluations` names a subject, an
  /// action and a resource, as for evaluation().
  [[nodiscard]] std::vector<AuthZenDecision> evaluations(
      const std::vector<AuthZenEvaluation>& evaluations) const;

  /// Returns the addresses of the API, as the PDP writes them. The cloud PDP answers this without
  /// checking the API key.
  [[nodiscard]] AuthZenMetadata metadata() const;

  /// Returns the actions that the roles of a subject on a resource allow, each with its resource
  /// type, such as `document:read`. An evaluation takes only the part after the colon. The PDP
  /// leaves out what a role in the tenant allows.
  ///
  /// `context` is merged with ClientOptions::context, and wins for the same name. Attribute-based
  /// rules are decided without it here. If your own policy code makes an attribute from the
  /// context, a rule on that attribute can decide otherwise than in evaluation().
  ///
  /// For a whole type, the result has each action that the subject may do on at least one object of
  /// the type. Ask evaluation() about an object before you allow anything on it.
  ///
  /// Pass a resource without a tenant here, because the PDP container can find nothing with one. An
  /// evaluation needs it.
  [[nodiscard]] std::vector<std::string> search_actions(const AuthZenSubject& subject,
                                                        const AuthZenResource& resource,
                                                        const JsonObject& context = {}) const;

  /// Returns the objects of a type on which a subject has a role.
  ///
  /// `context` is as in search_actions(): attribute-based rules are decided without it.
  ///
  /// This is not a decision. The PDP does not look at the action: it finds each object on which the
  /// subject has a role, whatever the role allows, and none that only a role in the tenant allows.
  /// Ask evaluations() about the objects before you allow anything.
  ///
  /// A result does not name the tenant of the object, and an evaluation needs it. Set
  /// AuthZenResource::tenant first. Client::get_user_permissions names the tenant of each object.
  ///
  /// The properties of a result are the stored attributes of the object. One that is called
  /// `tenant` is left out, because an evaluation would take it for the tenant. An evaluation of a
  /// result sends these properties, and in the PDP container they win over the attributes that the
  /// object has by then. Clear them first to decide without them.
  [[nodiscard]] std::vector<AuthZenResource> search_resources(const AuthZenSubject& subject,
                                                              std::string_view action,
                                                              std::string_view resource_type,
                                                              const JsonObject& context = {}) const;

  /// Returns the subjects who may do an action on a resource.
  ///
  /// The PDP finds users, whatever the type is, and nobody for a resource without a tenant. The PDP
  /// container finds a user whom only an attribute-based rule allows if the context has
  /// `enable_abac_authorized_users` set to true. The cloud PDP never does. Otherwise `context` is
  /// as in search_actions(): attribute-based rules are decided without it.
  [[nodiscard]] std::vector<AuthZenSubject> search_subjects(std::string_view subject_type,
                                                            std::string_view action,
                                                            const AuthZenResource& resource,
                                                            const JsonObject& context = {}) const;

 private:
  friend class Client;
  AuthZenService(std::shared_ptr<const detail::Caller> api, JsonObject context)
      : api_(std::move(api)), context_(std::move(context)) {}

  std::shared_ptr<const detail::Caller> api_;
  /// The context of the client, for every request.
  JsonObject context_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_AUTH_ZEN_H
