// Defines a type of object to protect, with the actions that users can do on it, and changes it. It
// needs PERMIT_API_KEY, and an environment without a resource `invoice`: the example creates this
// resource and deletes it at the end.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resources.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourcesService resources = client.resources();

    permit::ResourceCreate invoice(
        "invoice", "Invoice",
        {{"read", permit::ActionBlockEditable()}, {"pay", permit::ActionBlockEditable()}});
    invoice.type_attributes = {{"owner", "billing"}};
    resources.create(invoice);

    // Fields that are not set stay as they are, so the resource keeps its actions.
    permit::ResourceUpdate changes;
    changes.description = "A bill for a customer";
    resources.update("invoice", changes);

    permit::ResourceListOptions of_billing;
    of_billing.attributes = {{"owner", "billing"}};
    for (const permit::ResourceRead& resource : resources.all(of_billing)) {
      std::cout << resource.name << " has these actions:\n";
      for (const auto& action : resource.actions) std::cout << "  " << action.first << '\n';
    }

    // This removes the actions of the resource too.
    resources.remove("invoice");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
