#include <permit/services/environments.h>

#include "conformance/calls.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_environments(Calls& calls) {
  calls.add_list(
      "environments.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().environments().list(args.path("proj_id"), paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().environments().all(args.path("proj_id"), paging(args));
      });
}

}  // namespace permit::test
