// Shows a document only to a user who may read it. A check that fails is no decision, so it gives
// no access. It needs PERMIT_API_KEY, and a PDP at PERMIT_PDP_URL or at http://localhost:7766.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/errors.h>

namespace {

bool may_read(const permit::Client& client, const permit::User& user,
              const permit::Resource& document) {
  try {
    return client.check(user, "read", document);
  } catch (const permit::Error& error) {
    std::cerr << "The check failed. " << error.what() << '\n';
    return false;
  }
}

}  // namespace

int main() {
  try {
    const permit::Client client;

    permit::User alice("alice");
    alice.attributes = {{"department", "finance"}};
    permit::Resource report("document", "report-7");
    report.tenant = "default";

    std::cout << (may_read(client, alice, report) ? "Here is the report\n" : "No access\n");
  } catch (const std::exception& error) {
    // Not a failed check, but a mistake such as a setting that is missing.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
