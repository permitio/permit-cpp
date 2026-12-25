// The methods of the client itself.
#include <permit/checks.h>
#include <permit/client.h>

#include "conformance/calls.h"

namespace permit::test {
namespace {

/// An entry of `objects` in a case of filterObjects. The result has it as the case does.
struct Object {
  nlohmann::json given;
  Resource resource;
};

/// Returns whether a user or a resource is only a text, which can have the mark `$bytes`.
bool is_short(const nlohmann::json& json) { return !json.is_object() || json.contains("$bytes"); }

}  // namespace

template <>
struct Argument<User> {
  static User read(const nlohmann::json& json) {
    if (is_short(json)) return Argument<std::string>::read(json);
    FieldsOf fields(json, "User");
    User user = fields.required<std::string>("key");
    fields.plain("first_name", user.first_name);
    fields.plain("last_name", user.last_name);
    fields.plain("email", user.email);
    fields.plain("attributes", user.attributes);
    fields.finish();
    return user;
  }
};
template <>
struct Argument<Resource> {
  static Resource read(const nlohmann::json& json) {
    if (is_short(json)) return Argument<std::string>::read(json);
    FieldsOf fields(json, "Resource");
    const auto type = fields.required<std::string>("type");
    Resource resource = type;
    // The constructor splits a type with a colon, and the case wants it as it is.
    resource.type = type;
    resource.key.reset();
    fields.plain("key", resource.key);
    fields.plain("tenant", resource.tenant);
    fields.plain("attributes", resource.attributes);
    fields.plain("context", resource.context);
    fields.finish();
    return resource;
  }
};
template <>
struct Argument<CheckRequest> {
  static CheckRequest read(const nlohmann::json& json) {
    FieldsOf fields(json, "CheckRequest");
    CheckRequest check(fields.required<User>("user"), fields.required<std::string>("action"),
                       fields.required<Resource>("resource"));
    fields.plain("context", check.context);
    fields.finish();
    return check;
  }
};
template <>
struct Argument<Object> {
  static Object read(const nlohmann::json& json) { return {json, Argument<Resource>::read(json)}; }
};

template <>
struct Returned<Object> {
  static nlohmann::json write(const Object& object) { return object.given; }
};
template <>
struct Returned<Decision> {
  static nlohmann::json write(const Decision& decision) { return decision.allowed; }
};
template <>
struct Returned<TenantDetails> {
  static nlohmann::json write(const TenantDetails& tenant) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "key", tenant.key);
    put(json, "attributes", tenant.attributes);
    return json;
  }
};
template <>
struct Returned<ResourceDetails> {
  static nlohmann::json write(const ResourceDetails& resource) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "type", resource.type);
    put(json, "key", resource.key);
    put(json, "attributes", resource.attributes);
    return json;
  }
};
template <>
struct Returned<ObjectPermissions> {
  static nlohmann::json write(const ObjectPermissions& found) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "permissions", found.permissions);
    put(json, "roles", found.roles);
    put(json, "tenant", found.tenant);
    put(json, "resource", found.resource);
    return json;
  }
};
template <>
struct Returned<AuthorizedUserAssignment> {
  static nlohmann::json write(const AuthorizedUserAssignment& assignment) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "user", assignment.user);
    put(json, "tenant", assignment.tenant);
    put(json, "resource", assignment.resource);
    put(json, "role", assignment.role);
    return json;
  }
};
template <>
struct Returned<AuthorizedUsers> {
  static nlohmann::json write(const AuthorizedUsers& found) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "resource", found.resource);
    put(json, "tenant", found.tenant);
    put(json, "users", found.users);
    return json;
  }
};
template <>
struct Returned<LocalRoleAssignment> {
  static nlohmann::json write(const LocalRoleAssignment& assignment) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "user", assignment.user);
    put(json, "role", assignment.role);
    put(json, "tenant", assignment.tenant);
    put(json, "resource_instance", assignment.resource_instance);
    return json;
  }
};
template <>
struct Returned<Scope> {
  static nlohmann::json write(const Scope& scope) {
    nlohmann::json json = nlohmann::json::object();
    put(json, "project", scope.project);
    put(json, "environment", scope.environment);
    return json;
  }
};

namespace {

JsonObject context_of(Arguments& args) {
  JsonObject context;
  args.body("context", context);
  return context;
}

LocalRoleAssignmentListOptions list_options(Arguments& args) {
  LocalRoleAssignmentListOptions options;
  args.paging(options);
  args.query("user", options.user);
  args.query("role", options.role);
  args.query("tenant", options.tenant);
  args.query("resource", options.resource);
  args.query("resource_instance", options.resource_instance);
  return options;
}

void add_checks(Calls& calls) {
  calls.add("permit.check", [](const Handle& handle, Arguments& args) {
    return handle.client().check(args.body<User>("user"), args.body<std::string>("action"),
                                 args.body<Resource>("resource"), context_of(args));
  });
  calls.add("permit.bulkCheck", [](const Handle& handle, Arguments& args) {
    return handle.client().bulk_check(args.body<std::vector<CheckRequest>>());
  });
  calls.add("permit.filterObjects", [](const Handle& handle, Arguments& args) {
    return handle.client().filter_objects(
        args.body<User>("user"), args.body<std::string>("action"),
        args.body<std::vector<Object>>("objects"),
        [](const Object& object) { return object.resource; }, context_of(args));
  });
  calls.add("permit.checkInAllTenants", [](const Handle& handle, Arguments& args) {
    return handle.client().check_in_all_tenants(args.body<User>("user"),
                                                args.body<std::string>("action"),
                                                args.body<Resource>("resource"), context_of(args));
  });
  calls.add("permit.checkUrl", [](const Handle& handle, Arguments& args) {
    return handle.client().check_url(args.body<User>("user"), args.body<std::string>("http_method"),
                                     args.body<std::string>("url"),
                                     args.body<std::string>("tenant"), context_of(args));
  });
}

void add_lists(Calls& calls) {
  calls.add("permit.getUserTenants", [](const Handle& handle, Arguments& args) {
    return handle.client().get_user_tenants(args.body<User>("user"), context_of(args));
  });
  calls.add("permit.getUserPermissions", [](const Handle& handle, Arguments& args) {
    UserPermissionsQuery query(args.body<User>("user"));
    args.body("tenants", query.tenants);
    args.body("resources", query.resources);
    args.body("resource_types", query.resource_types);
    query.context = context_of(args);
    return handle.client().get_user_permissions(query);
  });
  calls.add("permit.getAuthorizedUsers", [](const Handle& handle, Arguments& args) {
    return handle.client().get_authorized_users(args.body<std::string>("action"),
                                                args.body<Resource>("resource"), context_of(args));
  });
  calls.add_list(
      "permit.getLocalRoleAssignments",
      [](const Handle& handle, Arguments& args) {
        return handle.client().get_local_role_assignments(list_options(args));
      },
      [](const Handle& handle, Arguments& args) {
        return handle.client().get_all_local_role_assignments(list_options(args));
      });
}

}  // namespace

void add_permit(Calls& calls) {
  add_checks(calls);
  add_lists(calls);
  calls.add("permit.getScope",
            [](const Handle& handle, Arguments&) { return handle.client().get_scope(); });
}

}  // namespace permit::test
