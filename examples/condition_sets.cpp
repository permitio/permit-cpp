// Creates a set of users and a set of documents, for a rule as in condition_set_rules.cpp. It needs
// PERMIT_API_KEY, and an environment that has the resource `document` with the attribute
// `confidential`, but not the condition sets `staff` and `open_documents`.

#include <exception>
#include <iostream>
#include <string>

#include <permit/client.h>
#include <permit/services/condition_sets.h>

namespace {

/// Returns conditions with one test of one attribute.
permit::JsonObject where(const std::string& attribute, const permit::JsonObject& test) {
  return {{"allOf", permit::JsonArray{permit::JsonObject{{attribute, test}}}}};
}

}  // namespace

int main() {
  try {
    const permit::Client client;
    const permit::ConditionSetsService sets = client.condition_sets();

    permit::ConditionSetCreate staff("staff", "Staff");
    staff.type = permit::ConditionSetType::userset;
    staff.conditions = where("user.email", {{"contains", "@example.com"}});
    sets.create(staff);

    // A resource set also names the resource that it is for.
    permit::ConditionSetCreate open("open_documents", "Open documents");
    open.type = permit::ConditionSetType::resourceset;
    open.resource_id = "document";
    open.conditions = where("resource.confidential", {{"equals", false}});
    sets.create(open);

    // The API stores some conditions that it cannot apply, and names the problem later.
    for (const permit::ConditionSetRead& set : sets.all()) {
      std::cout << set.key << " is a " << set.type
                << (set.render_issue ? " with a problem\n" : "\n");
    }

    // This removes the rules of the sets too.
    sets.remove("open_documents");
    sets.remove("staff");
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
