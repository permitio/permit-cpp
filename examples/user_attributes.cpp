// Defines an attribute of users, saves a user with a value for it, and deletes both. It needs
// PERMIT_API_KEY, and an environment without a user attribute `office` and without a user `carol`.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/user_attributes.h>
#include <permit/services/users.h>

int main() {
  try {
    const permit::Client client;
    const permit::UserAttributesService attributes = client.user_attributes();

    permit::ResourceAttributeCreate office("office", permit::AttributeType::string);
    office.description = "Where the user works";
    const permit::ResourceAttributeRead created = attributes.create(office);
    std::cout << created.key << " is a " << created.type << '\n';

    // The conditions of a user set can now use the value.
    permit::UserCreate carol("carol");
    carol.attributes = {{"office", "Oslo"}};
    std::cout << "Created the user " << client.users().create(carol).key << '\n';

    client.users().remove("carol");
    attributes.remove("office");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
