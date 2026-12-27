#include <permit/services/resource_relations.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceRelationsService relations(const Handle& handle) {
  return handle.client().resource_relations();
}

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_resource_relations(Calls& calls) {
  calls.add_list(
      "resourceRelations.list",
      [](const Handle& handle, Arguments& args) {
        return relations(handle).list(args.path("resource_id"), paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return relations(handle).all(args.path("resource_id"), paging(args));
      });
  calls.add("resourceRelations.get", [](const Handle& handle, Arguments& args) {
    return relations(handle).get(args.path("resource_id"), args.path("relation_id"));
  });
  calls.add("resourceRelations.create", [](const Handle& handle, Arguments& args) {
    return relations(handle).create(args.path("resource_id"), args.body<RelationCreate>());
  });
  calls.add("resourceRelations.delete", [](const Handle& handle, Arguments& args) {
    relations(handle).remove(args.path("resource_id"), args.path("relation_id"));
  });
}

}  // namespace permit::test
