// Reads the API key of an environment, and works in that environment with it. It needs
// PERMIT_API_KEY with the API key of the organization or of the project `shop`, and in this project
// an environment `staging` without a real user `carol`: the example deletes this user if it created
// it.

#include <exception>
#include <iostream>
#include <stdexcept>

#include <permit/client.h>
#include <permit/services/api_keys.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::ApiKeyRead key = client.api_keys().get_environment_key("shop", "staging");
    // The secret of the key prints as [REDACTED]. Keep what reveal() returns out of logs too.
    std::cout << key << '\n';
    if (!key.secret) throw std::runtime_error("The reply has no secret");

    permit::ClientOptions options;
    options.api_key = key.secret->reveal();
    const permit::Client staging(options);
    const permit::UserSyncResult saved = staging.users().sync(permit::UserCreate("carol"));
    std::cout << saved.user.key << " is a user of staging\n";
    if (saved.created) staging.users().remove("carol");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
