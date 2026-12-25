#include <permit/services/resource_attributes.h>

#include "conformance/calls.h"
#include "generated/arguments.h"
#include "generated/results.h"

namespace permit::test {
namespace {

ResourceAttributesService resource_attributes(const Handle& handle) {
  return handle.client().resource_attributes();
}

ListOptions paging(Arguments& args) {
  ListOptions options;
  args.paging(options);
  return options;
}

}  // namespace

void add_resource_attributes(Calls& calls) {
  calls.add_list(
      "resourceAttributes.list",
      [](const Handle& handle, Arguments& args) {
        return resource_attributes(handle).list(args.path("resource_id"), paging(args));
      },
      [](const Handle& handle, Arguments& args) {
        return resource_attributes(handle).all(args.path("resource_id"), paging(args));
      });
  calls.add("resourceAttributes.get", [](const Handle& handle, Arguments& args) {
    return resource_attributes(handle).get(args.path("resource_id"), args.path("attribute_id"));
  });
  calls.add("resourceAttributes.create", [](const Handle& handle, Arguments& args) {
    return resource_attributes(handle).create(args.path("resource_id"),
                                              args.body<ResourceAttributeCreate>());
  });
  calls.add("resourceAttributes.update", [](const Handle& handle, Arguments& args) {
    return resource_attributes(handle).update(args.path("resource_id"), args.path("attribute_id"),
                                              args.body<ResourceAttributeUpdate>());
  });
  calls.add("resourceAttributes.delete", [](const Handle& handle, Arguments& args) {
    resource_attributes(handle).remove(args.path("resource_id"), args.path("attribute_id"));
  });
}

}  // namespace permit::test
