// Gets the service `user_invites` of a client. PERMIT_API_KEY has the API key.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/user_invites.h>

int main() {
  try {
    const permit::Client client;
    const permit::UserInvitesService user_invites = client.user_invites();
    static_cast<void>(user_invites);
    std::cout << client << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
