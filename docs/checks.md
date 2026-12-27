# Permission checks

Each question goes to the PDP with one request, unless this page says otherwise. If a call fails, it
throws a `permit::Error` and never returns an empty result. In the samples, `client` is a
`permit::Client`, and the code includes `<permit/permit.h>`.

| Question | Method | Cloud PDP |
| --- | --- | --- |
| May the user do this? | [`check`](#one-object) | Yes |
| Which of these checks pass? | [`bulk_check`](#different-checks-with-one-request) | Yes |
| Which objects of my list may the user see? | [`filter_objects`](#a-list-of-objects) | Yes |
| What may the user do, on which objects? | [`get_user_permissions`](#what-a-user-may-do) | Yes |
| In which tenants does the user have a role? | [`get_user_tenants`](#the-tenants-of-a-user) | Yes |
| In which tenants may the user do this? | [`check_in_all_tenants`](#the-tenants-of-a-user) | No |
| Who may do this? | [`get_authorized_users`](#who-may-do-something) | Yes |
| May the user send this HTTP request? | [`check_url`](#an-http-request) | No |
| Which role assignments does the PDP hold? | [`get_local_role_assignments`](#the-role-assignments-of-the-pdp) | No |
| The same kinds of questions in the terms of a standard | [`auth_zen`](#authzen) | Yes |

A method that the cloud PDP does not have throws a `permit::NotFoundError` there, and its text says
so. The cloud PDP also ignores attribute-based rules, and its reply does not say so.

## One object

The arguments of `check` are the user, the action, the resource and the context:

```cpp
permit::User alice("alice");
alice.attributes = {{"department", "finance"}};

permit::Resource report("document", "report-7");
report.tenant = "acme";
report.attributes = {{"classification", "internal"}};

const permit::JsonObject context = {{"ip", "192.0.2.7"}};
if (client.check(alice, "read", report, context)) {
  std::cout << "Alice may read the report\n";
}
```

A text can stand for the user and for the resource, as in `client.check("alice", "read",
"document:report-7")`:

| Resource | What the check is about |
| --- | --- |
| `"document"` | The resource type, in the default tenant |
| `"document:report-7"` | One object, in the default tenant |
| `permit::Resource("document")` with a `tenant` | The resource type, in that tenant |
| `permit::Resource("document", "report-7")` with a `tenant` | One object, in that tenant |

- **Tenant.** A resource that names no tenant is in the default tenant of the client. That is
  `default`, unless you [set another one](settings.md#default-tenant). The PDP counts the roles that
  the user has in the tenant that you name, and does not check that the object is in it. Take the
  tenant from your own data, and not from the request.
- **Keys.** The first colon of a text splits the type from the key. If a key comes from outside,
  pass it by itself, as in `permit::Resource("document", key)`. A blank key and a null pointer throw
  a `std::invalid_argument`, so a key that is missing never becomes a check of the whole type.
- **Attributes** of the user and the resource are for attribute-based rules. They count for this
  check only, and don't change what Permit has stored. Take them from data that you trust. How to
  write the values is in [Attributes](users-and-roles.md#attributes).
- **Context** is what your own policy code can read about the request, such as an IP address. The
  conditions of user sets and resource sets don't read it. The setting `context` of the client adds
  the same values to every check. `get_user_permissions`, `get_authorized_users` and the searches
  of AuthZEN decide attribute-based rules without the context.

## A list of objects

`filter_objects` takes a list, and returns the entries that the user may act on. The function says
which resource each entry is:

```cpp
struct Report {
  std::string id;
  std::string title;
};
std::vector<Report> reports(2);
reports[0].id = "report-7";
reports[0].title = "Budget";
reports[1].id = "report-8";
reports[1].title = "Salaries";

const auto resource_of = [](const Report& report) {
  permit::Resource resource("document", report.id);
  resource.tenant = "acme";
  return resource;
};
for (const Report& report : client.filter_objects("alice", "read", reports, resource_of)) {
  std::cout << report.title << '\n';
}
```

The PDP limits the size of a request and the time for it. Split a list with many thousands of
entries into several calls.

## Different checks with one request

`bulk_check` returns one decision for each check, in the same order:

```cpp
const std::vector<permit::Decision> decisions = client.bulk_check({
    permit::CheckRequest("alice", "read", "document:report-7"),
    permit::CheckRequest("alice", "delete", "document:report-7"),
});
const bool may_read = decisions[0].allowed;
const bool may_delete = decisions[1].allowed;
std::cout << "read: " << may_read << ", delete: " << may_delete << '\n';
```

If the client can't read one of the decisions, the whole call throws. An empty list returns an empty
list, and sends nothing.

## What a user may do

`get_user_permissions` returns the permissions by object. A name such as `__tenant:acme` stands for
the tenant, and what a role in the tenant allows is listed there:

```cpp
permit::UserPermissionsQuery query("alice");
query.tenants = {"acme"};
for (const auto& [object, found] : client.get_user_permissions(query)) {
  for (const std::string& permission : found.permissions) {
    std::cout << object << ": " << permission << '\n';
  }
}
```

- **Filters.** `tenants`, `resources` and `resource_types` narrow the result. Without them you get
  everything. An empty list throws a `std::invalid_argument`, so a lookup of yours that found
  nothing does not ask for everything.
- **A filter is no check.** Before you use an entry for one tenant, compare its `tenant` with that
  tenant. To allow something, ask `check`.
- **Attribute-based rules** count only with a PDP container, if the context has
  `enable_abac_user_permissions` set to `true`, and only for the types in `resource_types`. Name
  `__tenant` there too, to keep what the roles in tenants allow.

## The tenants of a user

`get_user_tenants` returns the tenants in which the user has a role. `check_in_all_tenants` returns
those in which the user may do the action:

```cpp
for (const permit::TenantDetails& tenant : client.get_user_tenants("alice")) {
  std::cout << "a role in " << tenant.key << '\n';
}
for (const permit::TenantDetails& tenant :
     client.check_in_all_tenants("alice", "read", "document")) {
  std::cout << "may read in " << tenant.key << '\n';
}
```

A role on one object does not count for `get_user_tenants`.

## Who may do something

`get_authorized_users` returns the users, and the roles that allow it to each of them:

```cpp
permit::Resource report("document", "report-7");
report.tenant = "acme";

for (const auto& [user, assignments] : client.get_authorized_users("read", report).users) {
  std::cout << user << " by " << assignments.front().role << '\n';
}
```

A user whom only an attribute-based rule allows is missing, unless a PDP container answers and the
context has `enable_abac_authorized_users` set to `true`.

## An HTTP request

`check_url` asks whether a user may send an HTTP request. The [URL mapping rules][mapping] of your
environment say which action and resource it is, and the PDP denies a URL without a rule:

```cpp
const std::string url = "https://app.example.com/documents/report-7";
if (!client.check_url("alice", "GET", url, "acme")) {
  std::cout << "No access\n";
}
```

The check is about the resource type of the rule. The parts of the URL are attributes, so a role on
one object does not count.

## The role assignments of the PDP

`get_local_role_assignments` reads one page of what a PDP container holds, and
`get_all_local_role_assignments` reads all of it:

```cpp
permit::LocalRoleAssignmentListOptions options;
options.tenant = "acme";
for (const permit::LocalRoleAssignment& held : client.get_all_local_role_assignments(options)) {
  std::cout << held.user << " is " << held.role << '\n';
}
```

A role assignment is data and not a decision. To allow something, ask `check`.

## AuthZEN

`auth_zen` asks the same kinds of questions in the terms of the [AuthZEN standard][authzen]:

```cpp
const permit::AuthZenSubject alice("user", "alice");
permit::AuthZenResource report("document", "report-7");
report.tenant = "acme";

const permit::AuthZenEvaluation question(alice, "read", report);
if (client.auth_zen().evaluation(question).decision) {
  std::cout << "Alice may read the report\n";
}
```

- **Tenant.** These calls never use the default tenant of the client. Name the tenant of each
  resource.
- **More questions.** `evaluations` makes several checks with one request. `search_subjects`,
  `search_resources` and `search_actions` look for who or what fits. They read every page of the
  result, with a request for each.
- **A search is no decision.** Send what it found to `evaluations` before you allow an action.

[This example](../examples/auth_zen.cpp) is a whole program.

## More

[Decisions](decisions.md) says how the client reads each reply of the PDP, and what the PDP leaves
out. [Errors, time limits and repeats](errors.md) says what to do if there is no decision.

[authzen]: https://openid.github.io/authzen/
[mapping]: https://docs.permit.io/how-to/enforce-permissions/url-mapping/url-mapping-check
