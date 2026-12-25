#include <permit/services/users.h>

#include "client/caller.h"

namespace permit {

UsersService UsersService::wait_for_sync(const SyncWait& wait) const {
  return UsersService(api_->with_wait(wait));
}

}  // namespace permit
