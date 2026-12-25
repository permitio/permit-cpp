// Creates a tenant for a new customer, adds its first user and changes the tenant. It needs
// PERMIT_API_KEY, and an environment without a tenant `acme` and without a user `dana`: the example
// creates both, and deletes them at the end.

#include <exception>
#include <iostream>

#include <permit/client.h>
#include <permit/services/tenants.h>

int main() {
  try {
    const permit::Client client;
    const permit::TenantsService tenants = client.tenants();

    // Throws permit::ConflictError if there is already a tenant with this key.
    permit::TenantCreate acme("acme", "Acme Inc");
    acme.description = "On trial until May";
    acme.attributes = {{"plan", "trial"}, {"seats", 5}};
    tenants.create(acme);

    permit::UserCreate dana("dana");
    dana.email = "dana@example.com";
    tenants.add_user("acme", dana);
    for (const permit::UserRead& user : tenants.all_tenant_users("acme")) {
      std::cout << user.key << " belongs to acme\n";
    }

    // Fields that are not set stay as they are, and nullptr clears one. New attributes replace all
    // old ones, so name each one that has to stay.
    permit::TenantUpdate paying;
    paying.description = nullptr;
    paying.attributes = {{"plan", "gold"}, {"seats", 5}};
    std::cout << tenants.update("acme", paying).name << " is a paying customer\n";

    // The user has no other tenant, so this deletes the user too.
    tenants.remove_user("acme", "dana");
    tenants.remove("acme");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
