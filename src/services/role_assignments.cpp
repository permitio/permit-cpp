#include <permit/services/role_assignments.h>

#include "client/caller.h"

namespace permit {

RoleAssignmentsService RoleAssignmentsService::wait_for_sync(const SyncWait& wait) const {
  return RoleAssignmentsService(api_->with_wait(wait));
}

}  // namespace permit
