#include <permit/checks.h>

#include <tuple>

namespace permit {

Resource::Resource(std::string_view type_or_object)
    : type(type_or_object.substr(0, type_or_object.find(':'))) {
  if (type.size() < type_or_object.size()) key = type_or_object.substr(type.size() + 1);
}

bool operator==(const LocalRoleAssignment& left, const LocalRoleAssignment& right) {
  return std::tie(left.user, left.role, left.tenant, left.resource_instance) ==
         std::tie(right.user, right.role, right.tenant, right.resource_instance);
}
bool operator!=(const LocalRoleAssignment& left, const LocalRoleAssignment& right) {
  return !(left == right);
}

}  // namespace permit
