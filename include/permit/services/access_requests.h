#ifndef PERMIT_SERVICES_ACCESS_REQUESTS_H
#define PERMIT_SERVICES_ACCESS_REQUESTS_H

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <permit/models.h>
#include <permit/page.h>

namespace permit {

class Client;
namespace detail {
class Caller;
}

/// The page and the filters of AccessRequestsService::list and AccessRequestsService::all. A filter
/// that is not set, which is `std::nullopt`, does not filter. A blank one throws
/// std::invalid_argument.
///
/// Early access: it can change in any version.
struct AccessRequestListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of requests on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only requests with this status.
  std::optional<RequestStatus> status{};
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

/// The requests of users for access. The client uses its API key, and each method acts as the user
/// that it takes: the one who asks in AccessRequestsService::create and
/// AccessRequestsService::cancel, and the reviewer in AccessRequestsService::approve and
/// AccessRequestsService::deny. The methods of ElementsService do the same as the logged-in user.
///
/// A method takes the key or the ID of the Elements configuration, the user and the tenant, and the
/// ID of the request. It throws std::invalid_argument, and sends nothing, for a text that cannot be
/// one, such as a blank text or one with a slash.
///
/// Each method throws UnauthorizedError also if the user or the tenant does not exist, or if the
/// user is not in the tenant.
///
/// Early access: it can change in any version.
class AccessRequestsService {
 public:
  /// Returns one page of the access requests that a user can see.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the user as whom the call acts, which is no filter for who made the requests.
  /// `options` has the page and the filters, such as AccessRequestListOptions::status.
  ///
  /// A user with level 1 or 2 in the configuration sees the requests of other users too. A user
  /// with level 3 sees only their own.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Page<AccessRequestListItem> list(
      std::string_view config, std::string_view user, std::string_view tenant,
      const AccessRequestListOptions& options = {}) const;
  /// Returns all access requests that a user can see and that match, from the page of the options
  /// on. Only a loop over them sends requests.
  ///
  /// `config`, `user` and `tenant` are those of list().
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] Paged<AccessRequestListItem> all(
      std::string_view config, std::string_view user, std::string_view tenant,
      const AccessRequestListOptions& options = {}) const;

  /// Returns an access request. The API refuses this for a user who may not review it, also for the
  /// one who made it. list() returns the requests of that user.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the reviewer. `request` is the ID of the request.
  ///
  /// Early access: it can change in any version.
  [[nodiscard]] AccessRequestRead get(std::string_view config, std::string_view user,
                                      std::string_view tenant, std::string_view request) const;

  /// Creates an access request for a user, and returns the request as the API stored it.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the user who asks. `request` names the role, and where the user wants to have
  /// it.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead create(std::string_view config, std::string_view user, std::string_view tenant,
                           const AccessRequestUserCreate& request) const;

  /// Approves an access request, which gives the user who made it the role that they asked for, in
  /// the tenant or on the resource instance of the request. Returns the request after the change.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the reviewer. `request` is the ID of the request, and `review` can have a
  /// comment.
  ///
  /// A reviewer is a user with level 1 in the configuration, or with level 2 if the role of the
  /// request is not itself at level 1. The API refuses reviewers of their own request, and a
  /// request that is not pending.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws std::invalid_argument, and sends nothing, if the review has a role. To give another
  /// role, first change the request with ElementsService::update_access_request_reviewer. Throws
  /// ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead approve(std::string_view config, std::string_view user, std::string_view tenant,
                            std::string_view request, const AccessRequestReview& review) const;

  /// Denies an access request, and returns the request after the change. The users who can approve
  /// it can also deny it.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the reviewer. `request` is the ID of the request, and `review` can have a
  /// comment.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead deny(std::string_view config, std::string_view user, std::string_view tenant,
                         std::string_view request, const AccessRequestReviewDeny& review) const;

  /// Cancels an access request, and returns the request after the change. Only the user who made it
  /// can do this, while it is pending, and the API refuses a user who may not manage users in the
  /// Elements configuration. For such a user, use ElementsService::cancel_access_request.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the user who made the request. `request` is the ID of the request.
  ///
  /// After a ConnectionError or a ServerError the server may have done it. The client does not send
  /// the request again, so read the status first.
  ///
  /// Throws ForbiddenError if the user may not do this, or if the request is not pending.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead cancel(std::string_view config, std::string_view user, std::string_view tenant,
                           std::string_view request) const;

  /// Changes the review of an access request, and returns the request after the change.
  ///
  /// `config` is the key or the ID of the Elements configuration, `tenant` that of the tenant, and
  /// `user` that of the reviewer. `request` is the ID of the request, and `review` has the new
  /// comment and the new role.
  ///
  /// The API has refused this call for every caller so far, so expect a ForbiddenError.
  ///
  /// Early access: it can change in any version.
  AccessRequestRead update_reviewer(std::string_view config, std::string_view user,
                                    std::string_view tenant, std::string_view request,
                                    const AccessRequestReview& review) const;

 private:
  friend class Client;
  explicit AccessRequestsService(std::shared_ptr<const detail::Caller> api)
      : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_ACCESS_REQUESTS_H
