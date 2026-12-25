#include <permit/services/relationship_tuples.h>

#include "client/caller.h"

namespace permit {

RelationshipTuplesService RelationshipTuplesService::wait_for_sync(const SyncWait& wait) const {
  return RelationshipTuplesService(api_->with_wait(wait));
}

}  // namespace permit
