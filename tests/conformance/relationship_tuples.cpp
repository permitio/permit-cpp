#include <permit/services/relationship_tuples.h>

#include <vector>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

RelationshipTuplesService tuples(const Handle& handle) {
  return handle.waiting(handle.client().relationship_tuples());
}

RelationshipTupleListOptions list_options(Arguments& args) {
  RelationshipTupleListOptions options;
  args.paging(options);
  args.query("object", options.object_key);
  args.query("object_type", options.object_type);
  args.query("relation", options.relation);
  args.query("subject", options.subject);
  args.query("subject_type", options.subject_type);
  args.query("tenant", options.tenant);
  return options;
}

}  // namespace

void add_relationship_tuples(Calls& calls) {
  calls.add_list(
      "relationshipTuples.list",
      [](const Handle& handle, Arguments& args) { return tuples(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return tuples(handle).all(list_options(args)); });
  calls.add_list(
      "relationshipTuples.listDetailed",
      [](const Handle& handle, Arguments& args) {
        return tuples(handle).list_detailed(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return tuples(handle).all_detailed(list_options(args));
      });
  calls.add("relationshipTuples.create", [](const Handle& handle, Arguments& args) {
    return tuples(handle).create(args.body<RelationshipTupleCreate>());
  });
  calls.add("relationshipTuples.delete", [](const Handle& handle, Arguments& args) {
    tuples(handle).remove(args.body<RelationshipTupleDelete>());
  });
  calls.add("relationshipTuples.bulkCreate", [](const Handle& handle, Arguments& args) {
    tuples(handle).bulk_create(args.body<std::vector<RelationshipTupleCreate>>());
  });
  calls.add("relationshipTuples.bulkDelete", [](const Handle& handle, Arguments& args) {
    tuples(handle).bulk_delete(args.body<std::vector<RelationshipTupleDelete>>());
  });
}

}  // namespace permit::test
