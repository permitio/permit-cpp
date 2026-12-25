# Users and roles

The client has a method for each part of the Permit API, such as `client.users()` and
`client.roles()`. It returns a small object with the calls, which you can keep or make each time. In
the samples, `client` is a `permit::Client`, and the code includes `<permit/permit.h>`.

The names of the calls are the same everywhere: `list`, `all`, `get`, `create`, `update` and
`remove`. The [examples](../README.md#examples) have a short program for each part.

## Save a user when they log in

`sync` creates the user, or updates the one with the same key:

```cpp
permit::UserCreate alice("alice");
alice.email = "alice@example.com";
alice.first_name = "Alice";

const permit::UserSyncResult result = client.users().sync(alice);
std::cout << result.user.key << (result.created ? " is new\n" : " is back\n");
```

- The constructor takes what the API needs. Set the other members by name.
- A member that you leave out stays as it is, and `sync` never removes a role.
- Use a key that never changes, such as the ID of the user in your database. An email can change.
- The client repeats `sync` after a lost reply. If the first request created the user, `created` is
  then `false`. Don't use it for a step that must not be missed.

## Give a role in a tenant

A tenant is a customer or a team of your application. Create it once, and then give users their
roles in it:

```cpp
client.tenants().create(permit::TenantCreate("acme", "Acme Inc."));

permit::UserRoleCreate viewer("viewer");
viewer.tenant = "acme";
client.users().assign_role("alice", viewer);

for (const permit::RoleAssignmentRead& held : client.users().get_assigned_roles("alice")) {
  std::cout << held.role << " in " << held.tenant.value_or("no tenant") << '\n';
}
```

`create` throws a `permit::ConflictError` if there is already a tenant with this key. `assign_role`
returns the same assignment if the user has the role already.

When the user leaves the team:

```cpp
client.users().unassign_role("alice", permit::UserRoleRemove("viewer", "acme"));
```

For a role on one object, set `resource_instance`, such as `document:report-7`, and use a role of
the resource. [This example](../examples/resource_roles.cpp) creates one.

## Many at once

`role_assignments` acts on several users with one request:

```cpp
std::vector<permit::RoleAssignmentCreate> assignments;
for (const std::string user : {"alice", "bob"}) {
  assignments.emplace_back("viewer", user);
  assignments.back().tenant = "acme";
}
client.role_assignments().bulk_assign(assignments);
```

`users`, `tenants`, `resource_instances` and `relationship_tuples` have such calls too, and
`roles().bulk_replace` does it for roles. Their names start with `bulk_`.

## Resources and roles in code

You can set up the resources and roles in the dashboard or in code. A permission is a resource and
one of its actions:

```cpp
std::map<std::string, permit::ActionBlockEditable> actions;
actions["read"].name = "Read";
actions["pay"].name = "Pay";
client.resources().create(permit::ResourceCreate("invoice", "Invoice", actions));

permit::RoleCreate accountant("accountant", "Accountant");
accountant.permissions = {"invoice:read"};
client.roles().create(accountant);
client.roles().assign_permissions("accountant", {"invoice:pay"});
```

`assign_permissions` and `remove_permissions` change some permissions of a role. An `update` with
`permissions` replaces all of them, and an empty list takes all of them away.

## Attributes

Attributes are a `permit::JsonObject`. A value can be a text, a number, `true`, `false`, `nullptr`,
a list or another object. A list and an object inside another one need the name of their type:

```cpp
permit::UserCreate alice("alice");
alice.attributes = {{"level", 3},
                    {"teams", permit::JsonArray{"finance", "audit"}},
                    {"address", permit::JsonObject{{"country", "NL"}}}};
const permit::UserRead stored = client.users().sync(alice).user;

const auto level = stored.attributes.find("level");
if (level != stored.attributes.end()) {
  std::cout << "level " << level->second.as_int64() << '\n';
}
```

- New attributes in a `sync` or an `update` replace all old ones, so send every one that has to
  stay.
- `as_int64`, `as_string` and the others throw a `std::logic_error` if the value is something else.
  `type` says what it is.
- For a list that is the only item of a list, write
  `permit::JsonArray{permit::Json(permit::JsonArray{1, 2})}`. Without `permit::Json`, some
  compilers, such as Clang before version 20, make the list `[1,2]` and not `[[1,2]]`.
- `permit::Json::parse` reads a JSON text, and `dump` writes one.
- A number has to fit into 64 bits. Send a longer one as a text.

## Another project or environment

The client acts on the project and environment of its API key. If the key can reach others,
`with_scope` returns a client for one of them, on the same connections:

```cpp
const permit::Client staging = client.with_scope(permit::Scope("my-project", "staging"));
std::cout << staging.users().get("alice").key << '\n';
```

**The scope is only for calls to the Permit API.** It does not change decisions: `staging.check`
asks the same PDP, which decides with the data of its own environment. To check permissions in
another environment, create a client with the URL of a PDP for it.

## Personal data and secrets

`<<` prints an object of the API without its emails, names and attributes:

```cpp
permit::UserCreate alice("alice");
alice.email = "alice@example.com";
std::cout << alice << '\n';
```

It prints:

```text
UserCreate{key=alice, email=[REDACTED]}
```

The keys still show, so use keys that say nothing about a person. The members, such as
`alice.email`, hold the values.

A credential in a reply is a `permit::Secret`. It has no `<<`, and `reveal` returns the text:

```cpp
const permit::ElementsLogin login = client.elements().login_as("alice", "acme");
if (login.error) throw std::runtime_error("Permit refused the login: " + *login.error);
const std::string url = login.redirect_url.reveal();
```

This URL logs the user in to [Permit Elements][elements]. Send only this user to it.

## More

- [Lists](lists.md) says how to read `list` and `all`.
- [Null and not set](null-and-not-set.md) says how to clear a value.
- [Facts through the PDP](facts-through-the-pdp.md) lets the next check see a change.

[elements]: https://docs.permit.io/embeddable-uis/overview
