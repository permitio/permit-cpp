#include <permit/services/api_keys.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ApiKeysService api_keys(const Handle& handle) { return handle.client().api_keys(); }

ApiKeyListOptions list_options(Arguments& args) {
  ApiKeyListOptions options;
  args.paging(options);
  args.query("object_type", options.object_type);
  args.query("proj_id", options.project_id);
  return options;
}

}  // namespace

void add_api_keys(Calls& calls) {
  calls.add_list(
      "apiKeys.list",
      [](const Handle& handle, Arguments& args) {
        return api_keys(handle).list(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return api_keys(handle).all(list_options(args));
      });
  calls.add("apiKeys.get", [](const Handle& handle, Arguments& args) {
    return api_keys(handle).get(args.path("api_key_id"));
  });
  calls.add("apiKeys.getEnvironmentKey", [](const Handle& handle, Arguments& args) {
    return api_keys(handle).get_environment_key(args.path("proj_id"), args.path("env_id"));
  });
  calls.add("apiKeys.create", [](const Handle& handle, Arguments& args) {
    return api_keys(handle).create(args.body<ApiKeyCreate>());
  });
  calls.add("apiKeys.delete", [](const Handle& handle, Arguments& args) {
    api_keys(handle).remove(args.path("api_key_id"));
  });
  calls.add("apiKeys.rotateSecret", [](const Handle& handle, Arguments& args) {
    return api_keys(handle).rotate_secret(args.path("api_key_id"));
  });
}

}  // namespace permit::test
