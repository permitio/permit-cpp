#include <permit/services/pdps.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_pdps(Calls& calls) {
  calls.add_list(
      "pdps.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().pdps().list(paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().pdps().all(paging(args));
      });
  calls.add("pdps.refresh", [](const Handle& handle, Arguments& args) {
    return handle.client().pdps().refresh(args.body<PdpDataRefreshRequest>());
  });
  calls.add("pdps.refreshPdp", [](const Handle& handle, Arguments& args) {
    return handle.client().pdps().refresh_pdp(args.path("pdp_id"),
                                              args.body<PdpDataRefreshRequest>());
  });
}

}  // namespace permit::test
