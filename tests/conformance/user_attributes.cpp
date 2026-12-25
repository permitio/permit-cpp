#include <permit/services/user_attributes.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

UserAttributesService user_attributes(const Handle& handle) {
  return handle.client().user_attributes();
}

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_user_attributes(Calls& calls) {
  calls.add_list(
      "userAttributes.list",
      [](const Handle& handle, Arguments& args) {
        return user_attributes(handle).list(paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return user_attributes(handle).all(paging(args));
      });
  calls.add("userAttributes.get", [](const Handle& handle, Arguments& args) {
    return user_attributes(handle).get(args.path("attribute_id"));
  });
  calls.add("userAttributes.create", [](const Handle& handle, Arguments& args) {
    return user_attributes(handle).create(args.body<ResourceAttributeCreate>());
  });
  calls.add("userAttributes.update", [](const Handle& handle, Arguments& args) {
    return user_attributes(handle).update(args.path("attribute_id"),
                                          args.body<ResourceAttributeUpdate>());
  });
  calls.add("userAttributes.delete", [](const Handle& handle, Arguments& args) {
    user_attributes(handle).remove(args.path("attribute_id"));
  });
}

}  // namespace permit::test
