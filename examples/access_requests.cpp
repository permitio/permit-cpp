// Asks for a role as one user, approves it as another, and takes the role back. It needs
// PERMIT_API_KEY, and an environment with the users `alice` and `dana` in the tenant `engineering`,
// where `alice` is no `editor` yet. The Elements configuration `document-access` is an approval
// flow in which the role of `dana` has level 1, and the role `editor` has level 3. Access requests
// are early access.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/errors.h>
#include <permit/services/access_requests.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::AccessRequestsService requests = client.access_requests();

    permit::AccessRequestUserCreate wish(
        permit::AccessRequestCreateDetails("engineering", "editor"));
    wish.reason = "I write the next report";
    const permit::AccessRequestRead asked =
        requests.create("document-access", "alice", "engineering", wish);
    std::cout << "The request of alice is " << asked.status << '\n';

    permit::AccessRequestReview review;
    review.reviewer_comment = "Welcome";
    const permit::AccessRequestRead reviewed =
        requests.approve("document-access", "dana", "engineering", asked.id, review);
    std::cout << "Now it is " << reviewed.status << '\n';

    client.users().unassign_role("alice", permit::UserRoleRemove("editor", "engineering"));
  } catch (const permit::ForbiddenError& error) {
    std::cerr << "dana is no reviewer, or somebody was faster: " << error.what() << '\n';
    return 1;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
