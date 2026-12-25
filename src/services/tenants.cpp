#include <permit/services/tenants.h>

#include "client/caller.h"

namespace permit {

TenantsService TenantsService::wait_for_sync(const SyncWait& wait) const {
  return TenantsService(api_->with_wait(wait));
}

}  // namespace permit
