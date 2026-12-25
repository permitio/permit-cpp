// Saves a document of a tenant with the attributes that policies use. It needs PERMIT_API_KEY, and
// an environment with the tenant `default` and the resource `document`, but without a real
// `document:report-8`: the example creates this instance and deletes it.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/errors.h>
#include <permit/services/resource_instances.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceInstancesService instances = client.resource_instances();

    permit::ResourceInstanceCreate report("report-8", "document", "default");
    report.attributes = {{"confidential", true}, {"owner", "carol"}};
    instances.create(report);

    // New attributes replace all old ones, so this report has no owner any more.
    permit::ResourceInstanceUpdate changes;
    changes.attributes = {{"confidential", false}};
    instances.update("document:report-8", changes);

    permit::ResourceInstanceListOptions documents;
    documents.tenant = "default";
    documents.resource = "document";
    for (const permit::ResourceInstanceRead& each : instances.all(documents)) {
      std::cout << each.key << " has " << permit::Json(each.attributes).dump() << '\n';
    }

    // This deletes the relationships of the instance and the roles on it too.
    instances.remove("document:report-8");
    try {
      static_cast<void>(instances.get("document:report-8"));
    } catch (const permit::NotFoundError&) {
      std::cout << "report-8 is gone\n";
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
