#include <permit/services/user_invites.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

Call list_call(const UserInviteListOptions& options) {
  Call call = Call::in_scope(routes::list_user_invites);
  call.query.add_key("role", options.role)
      .add_key("search", options.search)
      .add_key("tenant", options.tenant);
  return call;
}

}  // namespace

Page<UserInviteRead> UserInvitesService::list(const UserInviteListOptions& options) const {
  api_->require_open();
  return api_->list<UserInviteRead>(list_call(options), detail::paging(options));
}

Paged<UserInviteRead> UserInvitesService::all(const UserInviteListOptions& options) const {
  api_->require_open();
  return api_->all<UserInviteRead>(list_call(options), detail::paging(options));
}

UserInviteRead UserInvitesService::get(std::string_view invite) const {
  return api_->read<UserInviteRead>(Call::in_scope(routes::get_user_invite, {invite}));
}

UserInviteRead UserInvitesService::create(const UserInviteCreate& invite) const {
  api_->require_open();
  Call call = Call::in_scope(routes::create_user_invite);
  call.body = Codec<UserInviteCreate>::write(invite);
  return api_->read<UserInviteRead>(call);
}

UserInviteRead UserInvitesService::update(std::string_view invite,
                                          const UserInviteUpdate& changes) const {
  api_->require_open();
  Call call = Call::in_scope(routes::update_user_invite, {invite});
  call.body = Codec<UserInviteUpdate>::write(changes);
  return api_->read<UserInviteRead>(call);
}

void UserInvitesService::remove(std::string_view invite) const {
  api_->run(Call::in_scope(routes::delete_user_invite, {invite}));
}

UserRead UserInvitesService::approve(std::string_view invite,
                                     const UserInviteApprove& approval) const {
  Call call = Call::in_scope(routes::approve_user_invite, {invite});
  call.body = Codec<UserInviteApprove>::write(approval);
  return api_->read<UserRead>(call);
}

}  // namespace permit
