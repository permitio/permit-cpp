#include <permit/services/user_invites.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

UserInvitesService user_invites(const Handle& handle) { return handle.client().user_invites(); }

UserInviteListOptions list_options(Arguments& args) {
  UserInviteListOptions options;
  args.paging(options);
  args.query("role", options.role);
  args.query("search", options.search);
  args.query("tenant", options.tenant);
  return options;
}

}  // namespace

void add_user_invites(Calls& calls) {
  calls.add_list(
      "userInvites.list",
      [](const Handle& handle, Arguments& args) {
        return user_invites(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return user_invites(handle).all(list_options(args));
      });
  calls.add("userInvites.get", [](const Handle& handle, Arguments& args) {
    return user_invites(handle).get(args.path("user_invite_id"));
  });
  calls.add("userInvites.create", [](const Handle& handle, Arguments& args) {
    return user_invites(handle).create(args.body<UserInviteCreate>());
  });
  calls.add("userInvites.update", [](const Handle& handle, Arguments& args) {
    return user_invites(handle).update(args.path("user_invite_id"), args.body<UserInviteUpdate>());
  });
  calls.add("userInvites.delete", [](const Handle& handle, Arguments& args) {
    user_invites(handle).remove(args.path("user_invite_id"));
  });
  calls.add("userInvites.approve", [](const Handle& handle, Arguments& args) {
    return user_invites(handle).approve(args.path("user_invite_id"),
                                        args.body<UserInviteApprove>());
  });
}

}  // namespace permit::test
