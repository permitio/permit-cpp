#include <permit/services/users.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

UsersService users(const Handle& handle) { return handle.waiting(handle.client().users()); }

}  // namespace

void add_users(Calls& calls) {
  calls.add("users.get", [](const Handle& handle, Arguments& args) {
    return users(handle).get(args.path("user_id"));
  });
  calls.add("users.create", [](const Handle& handle, Arguments& args) {
    return users(handle).create(args.body<UserCreate>());
  });
}

}  // namespace permit::test
