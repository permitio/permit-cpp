// Shows what a user was denied during the last day, the newest first. PERMIT_API_KEY has the API
// key.

#include <chrono>
#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/audit_logs.h>

int main() {
  try {
    const permit::Client client;

    permit::AuditLogListOptions denied;
    denied.users = {"bob"};
    denied.decision = false;
    denied.to =
        std::chrono::time_point_cast<std::chrono::microseconds>(std::chrono::system_clock::now());
    denied.from = *denied.to - std::chrono::hours(24);

    // One page is enough here. all() reads the older ones too.
    for (const permit::AuditLogRead& log : client.audit_logs().list(denied).items) {
      std::cout << log.user_key.value_or("someone") << " may not " << log.action.value_or("act")
                << " on " << log.resource_type.value_or("a resource") << '\n';
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
