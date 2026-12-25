#include <permit/services/users.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

UserRead UsersService::get(std::string_view user) const {
  return api_->read<UserRead>(Call::fact(routes::get_user, {user}));
}

UserRead UsersService::create(const UserCreate& user) const {
  Call call = Call::fact(routes::create_user);
  call.body = Codec<UserCreate>::write(user);
  return api_->read<UserRead>(call);
}

UsersService UsersService::wait_for_sync(const SyncWait& wait) const {
  return UsersService(api_->with_wait(wait));
}

}  // namespace permit
