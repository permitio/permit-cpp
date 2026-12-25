#include <permit/services/relationship_tuples.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
using detail::Route;
namespace routes = detail::routes;

Call list_call(const Route& route, const RelationshipTupleListOptions& options) {
  Call call = Call::fact(route);
  call.query.add_key("object", options.object_key)
      .add_key("object_type", options.object_type)
      .add_key("relation", options.relation)
      .add_key("subject", options.subject)
      .add_key("subject_type", options.subject_type)
      .add_key("tenant", options.tenant);
  return call;
}

}  // namespace

Page<RelationshipTupleRead> RelationshipTuplesService::list(
    const RelationshipTupleListOptions& options) const {
  api_->require_open();
  return api_->list<RelationshipTupleRead>(list_call(routes::list_relationship_tuples, options),
                                           detail::paging(options));
}

Paged<RelationshipTupleRead> RelationshipTuplesService::all(
    const RelationshipTupleListOptions& options) const {
  api_->require_open();
  return api_->all<RelationshipTupleRead>(list_call(routes::list_relationship_tuples, options),
                                          detail::paging(options));
}

Page<RelationshipTupleDetailedRead> RelationshipTuplesService::list_detailed(
    const RelationshipTupleListOptions& options) const {
  api_->require_open();
  return api_->list<RelationshipTupleDetailedRead>(
      list_call(routes::list_relationship_tuples_detailed, options), detail::paging(options));
}

Paged<RelationshipTupleDetailedRead> RelationshipTuplesService::all_detailed(
    const RelationshipTupleListOptions& options) const {
  api_->require_open();
  return api_->all<RelationshipTupleDetailedRead>(
      list_call(routes::list_relationship_tuples_detailed, options), detail::paging(options));
}

RelationshipTupleRead RelationshipTuplesService::create(
    const RelationshipTupleCreate& tuple) const {
  Call call = Call::fact(routes::create_relationship_tuple);
  call.body = Codec<RelationshipTupleCreate>::write(tuple);
  return api_->read<RelationshipTupleRead>(call);
}

void RelationshipTuplesService::remove(const RelationshipTupleDelete& tuple) const {
  Call call = Call::fact(routes::delete_relationship_tuple);
  call.body = Codec<RelationshipTupleDelete>::write(tuple);
  api_->run(call);
}

void RelationshipTuplesService::bulk_create(
    const std::vector<RelationshipTupleCreate>& tuples) const {
  Call call = Call::fact(routes::bulk_create_relationship_tuples);
  call.body =
      JsonObject{{"operations", Codec<std::vector<RelationshipTupleCreate>>::write(tuples)}};
  api_->run(call);
}

void RelationshipTuplesService::bulk_delete(
    const std::vector<RelationshipTupleDelete>& tuples) const {
  Call call = Call::fact(routes::bulk_delete_relationship_tuples);
  call.body = JsonObject{{"idents", Codec<std::vector<RelationshipTupleDelete>>::write(tuples)}};
  api_->run(call);
}

RelationshipTuplesService RelationshipTuplesService::wait_for_sync(const SyncWait& wait) const {
  return RelationshipTuplesService(api_->with_wait(wait));
}

}  // namespace permit
