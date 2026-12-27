// Creates a role on single documents, gives it to the owner of the folder too, and deletes it. It
// needs PERMIT_API_KEY, and an environment with the resource `document`, which has the actions
// `read` and `write`, the resource `folder`, which has the role `owner`, and the relation `parent`
// from a document to its folder. If `document` has a role `editor` already, the example fails and
// changes nothing.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/resource_roles.h>

int main() {
  try {
    const permit::Client client;
    const permit::ResourceRolesService roles = client.resource_roles();

    // A permission of a resource role is only the action, because the resource is known.
    permit::ResourceRoleCreate editor("editor", "Editor");
    editor.permissions = {"read", "write"};
    std::cout << "Created the role " << roles.create("document", editor).key << '\n';

    // The owner of a folder is an editor of each document whose `parent` is this folder.
    const permit::DerivedRoleRuleRead rule = roles.create_role_derivation(
        "document", "editor", permit::DerivedRoleRuleCreate("owner", "folder", "parent"));
    std::cout << "The " << rule.role << " of a " << rule.on_resource << " gets it on documents\n";

    // With this, a user who has any direct role on a document does not get the derived role there.
    permit::RoleDerivationSettings conditions;
    conditions.no_direct_roles_on_object = true;
    roles.update_role_derivation_conditions("document", "editor", conditions);

    // This removes the derivation of the role too.
    roles.remove("document", "editor");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
