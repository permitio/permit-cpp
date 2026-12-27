#include <permit/services/resource_relations.h>

#include "client/caller.h"
#include "generated/codecs.h"
#include "generated/routes.h"

namespace permit {
namespace {

using detail::Call;
using detail::Codec;
namespace routes = detail::routes;

}  // namespace

Page<RelationRead> ResourceRelationsService::list(std::string_view resource,
                                                  const ListOptions& options) const {
  return api_->list<RelationRead>(Call::in_scope(routes::list_resource_relations, {resource}),
                                  options);
}

Paged<RelationRead> ResourceRelationsService::all(std::string_view resource,
                                                  const ListOptions& options) const {
  return api_->all<RelationRead>(Call::in_scope(routes::list_resource_relations, {resource}),
                                 options);
}

RelationRead ResourceRelationsService::get(std::string_view resource,
                                           std::string_view relation) const {
  return api_->read<RelationRead>(
      Call::in_scope(routes::get_resource_relation, {resource, relation}));
}

RelationRead ResourceRelationsService::create(std::string_view resource,
                                              const RelationCreate& relation) const {
  Call call = Call::in_scope(routes::create_resource_relation, {resource});
  call.body = Codec<RelationCreate>::write(relation);
  return api_->read<RelationRead>(call);
}

void ResourceRelationsService::remove(std::string_view resource, std::string_view relation) const {
  api_->run(Call::in_scope(routes::delete_resource_relation, {resource, relation}));
}

}  // namespace permit
