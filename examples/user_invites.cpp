// Invites a person to a tenant, and makes them a user when they accept. It needs PERMIT_API_KEY,
// and an environment with the tenant `default` and the role `viewer`, but without a user `carol`:
// the example creates this user, and deletes it at the end.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/roles.h>
#include <permit/services/tenants.h>
#include <permit/services/user_invites.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::UserInvitesService invites = client.user_invites();

    // An invite takes the IDs of the role and the tenant, and not their keys.
    permit::UserInviteCreate carol("carol@example.com", client.roles().get("viewer").id,
                                   client.tenants().get("default").id,
                                   permit::UserInviteStatus::pending);
    carol.key = "carol";
    const permit::UserInviteRead invite = invites.create(carol);
    std::cout << "the invite is " << invite.status << '\n';

    // The email has to be that of the invite.
    const permit::UserRead user =
        invites.approve(invite.id, permit::UserInviteApprove(invite.email, "carol"));
    std::cout << user.key << " is a user now\n";

    invites.remove(invite.id);
    client.users().remove("carol");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
