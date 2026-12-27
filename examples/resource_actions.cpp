// Adds an action to a resource, and changes it. It needs PERMIT_API_KEY, and an environment with
// the resource `document`, but without its action `share`: the example creates this action and
// deletes it at the end.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_actions.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceActionsService actions = client.resource_actions();

    // Nobody may do a new action until a role or a condition set rule allows it.
    permit::ResourceActionCreate share("share", "Share");
    share.attributes = {{"risk", "high"}};
    const permit::ResourceActionRead created = actions.create("document", share);
    std::cout << "A role can now have the permission " << created.permission_name << '\n';

    // Fields that are not set stay as they are.
    permit::ResourceActionUpdate changes;
    changes.description = "Gives another user access";
    actions.update("document", "share", changes);

    permit::ResourceActionListOptions with_risk;
    with_risk.attributes = {{"risk", "high"}};
    for (const permit::ResourceActionRead& action : actions.all("document", with_risk)) {
      std::cout << action.name << ": " << action.description.value_or("no description") << '\n';
    }

    actions.remove("document", "share");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
