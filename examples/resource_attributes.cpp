// Defines an attribute of documents, describes it and deletes it. It needs PERMIT_API_KEY, and an
// environment with the resource `document`, which has no attribute `pages`.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_attributes.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceAttributesService attributes = client.resource_attributes();

    const permit::ResourceAttributeRead pages = attributes.create(
        "document", permit::ResourceAttributeCreate("pages", permit::AttributeType::number));
    std::cout << pages.key << " is a " << pages.type << '\n';

    // The type is not set here, so it stays as it is.
    permit::ResourceAttributeUpdate changes;
    changes.description = "How long the document is";
    attributes.update("document", "pages", changes);

    for (const permit::ResourceAttributeRead& each : attributes.all("document")) {
      std::cout << each.key << ": " << each.description.value_or("no description") << '\n';
    }

    // This also deletes the resource sets of documents whose conditions use the attribute.
    attributes.remove("document", "pages");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
