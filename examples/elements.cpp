// Logs a user in to Permit Elements. It needs PERMIT_API_KEY of an environment with the user
// `alice` in the tenant `engineering`. An application takes both from the session that it
// authenticated.

#include <exception>
#include <iostream>
#include <string>

#include <permit/client.h>
#include <permit/services/elements.h>

int main() {
  try {
    const permit::Client client;
    const permit::ElementsLogin login = client.elements().login_as("alice", "engineering");

    // A login that Permit refuses does not throw.
    if (login.error) {
      std::cerr << "The login failed: " << *login.error << '\n';
      return 1;
    }

    // The URL logs the user in, so send it only to the browser of this user, and never to a log.
    const std::string& url = login.redirect_url.reveal();
    std::cout << "Redirect alice: " << (url.empty() ? "no" : "yes") << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
