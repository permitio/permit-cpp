#include <permit/services/resource_instances.h>

#include "client/caller.h"

namespace permit {

ResourceInstancesService ResourceInstancesService::wait_for_sync(const SyncWait& wait) const {
  return ResourceInstancesService(api_->with_wait(wait));
}

}  // namespace permit
