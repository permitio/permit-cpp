// Gets the service `role_assignments` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/role_assignments.h>

int main() {
  try {
    const permit::Client client;
    const permit::RoleAssignmentsService role_assignments = client.role_assignments();
    static_cast<void>(role_assignments);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
