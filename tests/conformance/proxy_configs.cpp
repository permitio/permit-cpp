#include <permit/services/proxy_configs.h>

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

void add_proxy_configs(Calls& calls) {
  calls.add_list(
      "proxyConfigs.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().proxy_configs().list(paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().proxy_configs().all(paging(args));
      });
  calls.add("proxyConfigs.get", [](const Handle& handle, Arguments& args) {
    return handle.client().proxy_configs().get(args.path("proxy_config_id"));
  });
  calls.add("proxyConfigs.create", [](const Handle& handle, Arguments& args) {
    return handle.client().proxy_configs().create(args.body<ProxyConfigCreate>());
  });
  calls.add("proxyConfigs.update", [](const Handle& handle, Arguments& args) {
    return handle.client().proxy_configs().update(args.path("proxy_config_id"),
                                                  args.body<ProxyConfigUpdate>());
  });
  calls.add("proxyConfigs.delete", [](const Handle& handle, Arguments& args) {
    handle.client().proxy_configs().remove(args.path("proxy_config_id"));
  });
}

}  // namespace permit::test
