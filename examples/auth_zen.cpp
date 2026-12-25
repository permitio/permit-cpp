// Asks the PDP in the terms of AuthZEN whether a user may read a document. PERMIT_API_KEY has the
// API key, and PERMIT_PDP_URL the URL of the PDP.

#include <exception>
#include <iostream>
#include <string_view>

#include <permit/client.h>
#include <permit/services/auth_zen.h>

int main() {
  try {
    const permit::Client client;
    const permit::AuthZenService auth_zen = client.auth_zen();

    permit::AuthZenResource budget("document", "budget");
    // AuthZEN does not use the default tenant of the client.
    budget.tenant = "acme";

    const permit::AuthZenEvaluation read({"user", "john@example.com"}, "read", budget);
    const permit::AuthZenEvaluation remove({"user", "john@example.com"}, "delete", budget);
    // One decision for each question, in the same order.
    for (const permit::AuthZenDecision& answer : auth_zen.evaluations({read, remove})) {
      const std::string_view text = answer.decision ? "allowed" : "denied";
      std::cout << text << '\n';
    }
  } catch (const std::exception& error) {
    // A call that fails throws, so it never looks like a decision.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
