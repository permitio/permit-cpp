// Gets the service `audit_logs` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/audit_logs.h>

int main() {
  try {
    const permit::Client client;
    const permit::AuditLogsService audit_logs = client.audit_logs();
    static_cast<void>(audit_logs);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
