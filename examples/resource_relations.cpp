// Says that a document can be the parent of a comment. It needs PERMIT_API_KEY, and an environment
// with the resources `document` and `comment`, but without a relation `parent` of `comment`: the
// example creates this relation, and deletes it at the end.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_relations.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceRelationsService relations = client.resource_relations();

    // The relation belongs to the comment, and names the document as its subject. A relationship
    // tuple can then connect one comment with one document.
    relations.create("comment", permit::RelationCreate("parent", "Parent", "document"));

    for (const permit::RelationRead& relation : relations.all("comment")) {
      std::cout << "The " << relation.key << " of a comment is a " << relation.subject_resource
                << '\n';
    }

    // This deletes the relationship tuples of the relation too.
    relations.remove("comment", "parent");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
