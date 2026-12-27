// Puts a document into a folder, and lists what the folder holds. It needs PERMIT_API_KEY, and an
// environment with the tenant `default` and the resource `document`, which has the relation
// `parent` to the resource `folder`. There must be no real `folder:reports` and
// `document:report-7`: the example creates both and deletes them.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/relationship_tuples.h>
#include <permit/services/resource_instances.h>

int main() {
  try {
    const permit::Client client;
    const permit::RelationshipTuplesService tuples = client.relationship_tuples();

    // Neither the folder nor the document exists, so the API creates both in this tenant.
    permit::RelationshipTupleCreate tuple("folder:reports", "parent", "document:report-7");
    tuple.tenant = "default";
    tuples.create(tuple);

    permit::RelationshipTupleListOptions in_folder;
    in_folder.subject = "folder:reports";
    for (const permit::RelationshipTupleRead& each : tuples.all(in_folder)) {
      std::cout << each.object_key << " is in " << each.subject << '\n';
    }

    // This takes the document out of the folder. The document and the folder stay.
    tuples.remove(permit::RelationshipTupleDelete("folder:reports", "parent", "document:report-7"));
    client.resource_instances().bulk_delete({"folder:reports", "document:report-7"});
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
