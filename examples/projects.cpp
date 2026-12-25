// Gets the service `projects` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/projects.h>

int main() {
  try {
    const permit::Client client;
    const permit::ProjectsService projects = client.projects();
    static_cast<void>(projects);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
