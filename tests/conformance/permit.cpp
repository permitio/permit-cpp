// The methods of the client itself.
#include "conformance/calls.h"

namespace permit::test {

template <>
struct Returned<Scope> {
  static nlohmann::json write(const Scope& scope) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "project", scope.project);
    put(json, "environment", scope.environment);
    return json;
  }
};

void add_permit(Calls& calls) {
  calls.add("permit.getScope",
            [](const Handle& handle, Arguments&) { return handle.client().get_scope(); });
}

}  // namespace permit::test
