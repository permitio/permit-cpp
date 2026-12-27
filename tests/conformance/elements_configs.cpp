#include <permit/services/elements_configs.h>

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

void add_elements_configs(Calls& calls) {
  calls.add_list(
      "elementsConfigs.list",
      [](const Handle& handle, Arguments& args) {
        return handle.client().elements_configs().list(paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().elements_configs().all(paging(args));
      });
  calls.add("elementsConfigs.get", [](const Handle& handle, Arguments& args) {
    return handle.client().elements_configs().get(args.path("elements_config_id"));
  });
  calls.add("elementsConfigs.create", [](const Handle& handle, Arguments& args) {
    return handle.client().elements_configs().create(args.body<ElementsConfigCreate>());
  });
  calls.add("elementsConfigs.update", [](const Handle& handle, Arguments& args) {
    return handle.client().elements_configs().update(args.path("elements_config_id"),
                                                     args.body<ElementsConfigUpdate>());
  });
  calls.add("elementsConfigs.delete", [](const Handle& handle, Arguments& args) {
    handle.client().elements_configs().remove(args.path("elements_config_id"));
  });
}

}  // namespace permit::test
