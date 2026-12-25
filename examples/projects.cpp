// Creates a project, changes it, lists all projects and deletes it again. PERMIT_API_KEY has the
// API key of the organization. If there is already a project `billing-example`, nothing changes.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/projects.h>

int main() {
  try {
    const permit::Client client;
    const permit::ProjectsService projects = client.projects();

    // Without initial_environments, the project starts with a development and a production one.
    permit::ProjectCreate billing("billing-example", "Billing");
    billing.initial_environments = {permit::EnvironmentCreate("staging", "Staging")};
    projects.create(billing);

    // Fields that are not set stay as they are.
    permit::ProjectUpdate changes;
    changes.description = "Invoices and payments";
    projects.update("billing-example", changes);

    for (const permit::ProjectRead& project : projects.all()) {
      std::cout << project.key << ": " << project.name << '\n';
    }

    // This deletes the environments of the project with all their data.
    projects.remove("billing-example");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
