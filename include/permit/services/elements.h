#ifndef PERMIT_SERVICES_ELEMENTS_H
#define PERMIT_SERVICES_ELEMENTS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>
#include <permit/secret.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of ElementsService::list_access_requests and
/// ElementsService::all_access_requests. A filter that is not set, which is `std::nullopt`, does
/// not filter. A blank one throws std::invalid_argument.
///
/// Early access: it can change in any version.
struct ElementsAccessRequestListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of requests on a page, at most 100. If it is not set, `list_access_requests` reads
  /// 30, and `all_access_requests` reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only requests with this status.
  std::optional<RequestStatus> status{};
  /// Lists only requests in this tenant, by its key or ID. Set it also for the tenant that the user
  /// logged in to.
  std::optional<std::string> tenant{};
  /// Lists only requests for this role, by its key or ID.
  std::optional<std::string> role{};
  /// Lists only requests for this resource, by its key or ID.
  std::optional<std::string> resource{};
  /// Lists only requests for this resource instance, by its ID, or by its key without the resource,
  /// such as `doc-1`.
  ///
  /// An Elements configuration for the instances of a resource needs it: without it, the API
  /// answers with status 400. For a configuration for tenants, the API ignores it.
  std::optional<std::string> resource_instance{};
};

/// The page and the filters of ElementsService::list_operation_approvals. A filter that is not set,
/// which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
///
/// Early access: it can change in any version.
struct OperationApprovalListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of requests on a page, at most 100. If it is not set, the API returns 30.
  std::optional<int> per_page{};
  /// Lists only requests with this status.
  std::optional<RequestStatus> status{};
  /// Lists only requests for this resource, by its key or ID.
  std::optional<std::string> resource{};
  /// Lists only requests for this resource instance, by its key or ID.
  std::optional<std::string> resource_instance{};
};

/// Permit Elements, the embedded user interfaces.
///
/// ElementsService::login_as uses the API key. The other methods act as the logged-in user: they
/// send the token of that user in place of the API key, and the client does not keep it. The token
/// is ElementsLogin::elements_token of the reply to ElementsService::login_as. If a method throws
/// UnauthorizedError, the token is not valid or no longer valid, so log the user in again.
///
/// The methods with a token take the key or the ID of the Elements configuration, and the ID of the
/// request or the approval. They throw std::invalid_argument, and send nothing, for a text that
/// cannot be one, such as a blank text or one with a slash, and for a token that is empty or has a
/// space or a line break.
class ElementsService {
 public:
  /// Logs a user in to Permit Elements, in one tenant, and returns the URL to send the user to, and
  /// the tokens of the session. It takes the key or the ID of the user, and of the tenant that the
  /// user can see.
  ///
  /// The environment is the one that the API key belongs to. Client::with_scope does not change it.
  /// The key must belong to an environment and have write or admin access.
  ///
  /// The URL and the tokens log the user in, so do not log them.
  ///
  /// What your login route returns to the browser depends on the login method there. For `cookie`,
  /// redirect to the URL. For `bearer` and `header`, return the JSON object `{"url": "..."}` with
  /// the URL. For `supportsPrivateBrowser`, return the same object with
  /// ElementsLogin::elements_token as the `url`.
  ///
  /// A login that the API refuses does not throw. The reply then has ElementsLogin::error and
  /// ElementsLogin::error_code and no token, so check them before you use the URL.
  ElementsLogin login_as(std::string_view user, std::string_view tenant) const;

  /// Returns one page of the access requests that the user can see.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `options` has the page and the filters, such as
  /// ElementsAccessRequestListOptions::status.
  ///
  /// A user with level 1 or 2 in the configuration sees the requests of other users too. A user
  /// with level 3 sees only their own. To list the requests of one tenant, set
  /// ElementsAccessRequestListOptions::tenant, also if it is the one that the user logged in to.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<AccessRequestListItem> list_access_requests(
      std::string_view config, const Secret& elements_token,
      const ElementsAccessRequestListOptions& options = {}) const;
  /// Returns all access requests that the user can see and that match, from the page of the options
  /// on. Only a loop over them sends requests. For one tenant, set the filter as for
  /// list_access_requests().
  ///
  /// `config` and `elements_token` are those of list_access_requests().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<AccessRequestListItem> all_access_requests(
      std::string_view config, const Secret& elements_token,
      const ElementsAccessRequestListOptions& options = {}) const;

  /// Returns an access request. The API refuses this for a user who may not review it, also for the
  /// one who made it. list_access_requests() returns the requests of that user.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` is the ID of the request.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] AccessRequestRead get_access_request(std::string_view config,
                                                     const Secret& elements_token,
                                                     std::string_view request) const;

  /// Creates an access request for the user, and returns the request as the API stored it.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` names the role, and where the user wants
  /// to have it.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead create_access_request(std::string_view config, const Secret& elements_token,
                                          const AccessRequestUserCreate& request) const;

  /// Approves an access request, which gives the user who made it the role that they asked for, in
  /// the tenant or on the resource instance of the request. Returns the request after the change.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` is the ID of the request, and `review`
  /// can have a comment.
  ///
  /// A reviewer is a user with level 1 in the configuration, or with level 2 if the role of the
  /// request is not itself at level 1. The API refuses reviewers of their own request, and a
  /// request that is not pending.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws std::invalid_argument, and sends nothing, if the review has a role. To give another
  /// role, first change the request with update_access_request_reviewer(). Throws ForbiddenError if
  /// the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead approve_access_request(std::string_view config, const Secret& elements_token,
                                           std::string_view request,
                                           const AccessRequestReview& review) const;

  /// Denies an access request, and returns the request after the change. The users who can approve
  /// it can also deny it.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` is the ID of the request, and `review`
  /// can have a comment.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead deny_access_request(std::string_view config, const Secret& elements_token,
                                        std::string_view request,
                                        const AccessRequestReviewDeny& review) const;

  /// Cancels an access request, and returns the request after the change. Only the user who made it
  /// can do this, while it is pending.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` is the ID of the request.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead cancel_access_request(std::string_view config, const Secret& elements_token,
                                          std::string_view request) const;

  /// Changes the comment of a pending access request, and the role that it asks for. Returns the
  /// request after the change. If the review has a role, approve_access_request() then gives that
  /// role. Only a user who can approve the request with that role can do this.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `request` is the ID of the request, and `review`
  /// has the new comment and the new role.
  ///
  /// A review without a comment removes the earlier comment, here and when the request is approved
  /// or denied. After a change of the role, AccessRequestsService::list no longer returns the
  /// request, and approving it does not call the webhook of the configuration.
  /// list_access_requests() still returns it.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead update_access_request_reviewer(std::string_view config,
                                                   const Secret& elements_token,
                                                   std::string_view request,
                                                   const AccessRequestReview& review) const;

  /// Returns one page of the operation approvals that the user can review, in the tenant that they
  /// logged in to. It leaves out what the user asked for, unless they can review it too.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `options` has the page and the filters, such as
  /// OperationApprovalListOptions::status.
  ///
  /// There is no method that reads all pages, because a page can be empty before the last one. To
  /// read them all, set OperationApprovalListOptions::per_page, and read the next page while the
  /// number of the page times `per_page` is less than Page::total_count.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<OperationApprovalListItem> list_operation_approvals(
      std::string_view config, const Secret& elements_token,
      const OperationApprovalListOptions& options = {}) const;

  /// Returns an operation approval, to the user who asked for it or to a reviewer.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` is the ID of the operation approval.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] OperationApprovalRead get_operation_approval(std::string_view config,
                                                             const Secret& elements_token,
                                                             std::string_view approval) const;

  /// Creates an operation approval for the user, and returns it as the API stored it. If the
  /// resource instance does not exist, the API creates it, with a random key if the details name no
  /// instance.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` says for what the user asks: a resource
  /// or one of its instances, in a tenant.
  ///
  /// Early access: it can change in any version.
  OperationApprovalRead create_operation_approval(
      std::string_view config, const Secret& elements_token,
      const OperationApprovalUserCreate& approval) const;

  /// Approves an operation approval, and returns it after the change. This gives the user who asked
  /// for it the role `_Approved_` on the resource instance, and they keep it until it is
  /// unassigned.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` is the ID of the operation approval, and
  /// `review` can have a comment.
  ///
  /// A reviewer is a user with the role `_Reviewer_` on the resource instance. The API refuses
  /// reviewers of their own request, and a request that is not pending.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  OperationApprovalRead approve_operation_approval(std::string_view config,
                                                   const Secret& elements_token,
                                                   std::string_view approval,
                                                   const OperationApprovalReview& review) const;

  /// Denies an operation approval, and returns it after the change. The users who can approve it
  /// can also deny it.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` is the ID of the operation approval, and
  /// `review` can have a comment.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  OperationApprovalRead deny_operation_approval(std::string_view config,
                                                const Secret& elements_token,
                                                std::string_view approval,
                                                const OperationApprovalReview& review) const;

  /// Cancels an operation approval, and returns it after the change. Only the user who asked for it
  /// can do this, while it is pending.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` is the ID of the operation approval.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  OperationApprovalRead cancel_operation_approval(std::string_view config,
                                                  const Secret& elements_token,
                                                  std::string_view approval) const;

  /// Changes the comment of a pending operation approval, and returns it after the change. Only a
  /// reviewer can do this.
  ///
  /// `config` is the key or the ID of the Elements configuration, and `elements_token` is the
  /// ElementsLogin::elements_token of the user. `approval` is the ID of the operation approval, and
  /// `review` has the new comment.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  OperationApprovalRead update_operation_approval_reviewer(
      std::string_view config, const Secret& elements_token, std::string_view approval,
      const OperationApprovalReview& review) const;

 private:
  friend class Client;
  explicit ElementsService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ELEMENTS_H
