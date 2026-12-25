#include <permit/auth_zen.h>

#include <tuple>

namespace permit {

bool operator==(const AuthZenSubject& left, const AuthZenSubject& right) {
  return std::tie(left.type, left.id, left.properties) ==
         std::tie(right.type, right.id, right.properties);
}
bool operator!=(const AuthZenSubject& left, const AuthZenSubject& right) {
  return !(left == right);
}

bool operator==(const AuthZenResource& left, const AuthZenResource& right) {
  return std::tie(left.type, left.id, left.tenant, left.properties) ==
         std::tie(right.type, right.id, right.tenant, right.properties);
}
bool operator!=(const AuthZenResource& left, const AuthZenResource& right) {
  return !(left == right);
}

}  // namespace permit
