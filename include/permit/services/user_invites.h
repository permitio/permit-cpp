#ifndef PERMIT_SERVICES_USER_INVITES_H
#define PERMIT_SERVICES_USER_INVITES_H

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

/// The page and the filters of UserInvitesService::list and UserInvitesService::all. A filter that
/// is not set, which is `std::nullopt`, does not filter. A blank one throws std::invalid_argument.
struct UserInviteListOptions {
  /// The first page is 1.
  int page = 1;
  /// The number of invites on a page, at most 100. If it is not set, `list` reads 30, and `all`
  /// reads pages of 100.
  std::optional<int> per_page{};
  /// Lists only the invites to this role.
  std::optional<std::string> role{};
  /// Lists only the invites whose email, key or name has this text.
  std::optional<std::string> search{};
  /// Lists only the invites to this tenant.
  std::optional<std::string> tenant{};
};

/// The invites for people to become users with a role in a tenant.
///
/// A method that acts on one invite takes UserInviteRead::id, because the key of an invite is that
/// of the user. It throws std::invalid_argument, and sends nothing, for a text that cannot be an
/// ID, such as a blank text or one with a slash.
///
/// Invites always go to the API, also with ClientOptions::facts_via_pdp.
class UserInvitesService {
 public:
  /// Returns one page of the invites. Throws NotFoundError if the options name a role or a tenant
  /// that does not exist.
  [[nodiscard]] Page<UserInviteRead> list(const UserInviteListOptions& options = {}) const;
  /// Returns all invites that match, from the page of the options on. Only a loop over them sends
  /// requests.
  [[nodiscard]] Paged<UserInviteRead> all(const UserInviteListOptions& options = {}) const;

  /// Returns an invite. Throws NotFoundError if there is no such invite.
  [[nodiscard]] UserInviteRead get(std::string_view invite) const;

  /// Creates an invite, and returns it as the API stored it. The API sends no email.
  ///
  /// It takes the IDs of the role, the tenant and the resource instance, and not their keys. For a
  /// role in the tenant, do not set UserInviteCreate::resource_instance_id.
  UserInviteRead create(const UserInviteCreate& invite) const;

  /// Changes an invite, and returns it after the change.
  ///
  /// The changes have every field of the invite. The key, the names and the resource instance need
  /// a value, or `nullptr` to clear them. If one of them is not set, it throws
  /// std::invalid_argument and sends nothing, so that no value is lost by mistake.
  ///
  /// The API only stores a new status. With UserInviteStatus::approved, the invite counts as
  /// approved, but there is no user and no role assignment. Use approve() instead.
  ///
  /// Throws NotFoundError if there is no such invite.
  UserInviteRead update(std::string_view invite, const UserInviteUpdate& changes) const;

  /// Deletes an invite.
  ///
  /// Throws NotFoundError if there is no such invite, unless an earlier attempt of this call may
  /// have deleted it.
  void remove(std::string_view invite) const;

  /// Approves an invite. This creates the user, adds it to the tenant of the invite and assigns it
  /// the role of the invite. The email of the approval must be that of the invite.
  ///
  /// If there is already a user with the key, the API uses that user. If that user has another
  /// email or none, the API stores the email and the attributes of the approval. If the user has
  /// the same email already, the API ignores the attributes without an error. In that case, set
  /// them with UsersService::update.
  ///
  /// Returns the user, without the role that this call assigned. UsersService::get returns the user
  /// with it. For a role on a resource instance, use UsersService::get_assigned_roles.
  ///
  /// Throws ApiError with the status 400 if the invite is approved already, or if the email is not
  /// that of the invite. The text of the API is then only in ApiErrorDetails::detail and not in
  /// what(), because it can have personal data. Throws NotFoundError if there is no such invite.
  UserRead approve(std::string_view invite, const UserInviteApprove& approval) const;

 private:
  friend class Client;
  explicit UserInvitesService(std::shared_ptr<const detail::Caller> api) : api_(std::move(api)) {}

  std::shared_ptr<const detail::Caller> api_;
};

}  // namespace permit

#endif  // PERMIT_SERVICES_USER_INVITES_H
