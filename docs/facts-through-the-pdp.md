# Facts through the PDP

A PDP gets each change from Permit a moment after the call to the Permit API returns. A check right
after a write can still use the old data. For most applications that is fine. If yours needs the
change at once, send facts through the PDP container and let it wait. In the samples, the code
includes `<permit/permit.h>`.

Facts are the data that changes while your application runs: users, tenants, role assignments,
resource instances and relationship tuples. Resources, roles and rules are the policy, and always go
to the Permit API.

```cpp
using namespace std::chrono_literals;

permit::ClientOptions options;
options.facts_via_pdp = true;
options.wait_for_sync = permit::SyncWait(5s, permit::SyncPolicy::fail);
const permit::Client client(options);

permit::UserRoleCreate viewer("viewer");
viewer.tenant = "default";
client.users().assign_role("alice", viewer);

// The PDP knows the role now.
std::cout << (client.check("alice", "read", "document") ? "Allowed" : "Denied") << '\n';
```

## What goes through the PDP

With `facts_via_pdp`, the calls of `users`, `tenants`, `role_assignments`, `resource_instances` and
`relationship_tuples` go to the container, which sends each one on to the Permit API. There is one
exception: `users().get_assigned_roles` always asks the Permit API.

These calls wait, if `wait_for_sync` is set:

| Method of the client | Calls that wait |
| --- | --- |
| `users` | `create`, `update`, `sync`, `assign_role`, `unassign_role` |
| `tenants` | `create` |
| `role_assignments` | `assign`, `unassign` |
| `resource_instances` | `create`, `update` |
| `relationship_tuples` | `create` |

No other call waits, also no `remove` and no `bulk_` call. For a user with role assignments, the
wait is for the user, and a role can come later. To wait for a role, assign it by itself.

## How long it waits

`permit::SyncWait` has a time, and what to do if the change takes longer:

| Second argument | If the change does not arrive in time |
| --- | --- |
| `permit::SyncPolicy::fail` | The call throws a `permit::ApiError` with status 424, **although Permit has made the change**. Don't send it again. |
| `permit::SyncPolicy::ignore` | The call returns as usual. |
| None | The settings of the container decide. By default that is `ignore`. |

The time is added to the [time limit](errors.md#time-limits) of the call. That is `api_timeout`,
also through the PDP. `pdp_timeout` is only for checks.

Keep the time to wait well below 60 seconds: by default, the container ends a call after that time
with status 502, even if Permit has made the change. The call can then throw a
`permit::ServerError`.

For another wait in one place, ask the service for a copy:

```cpp
using namespace std::chrono_literals;

permit::ClientOptions options;
options.facts_via_pdp = true;
const permit::Client client(options);

const permit::UsersService patient = client.users().wait_for_sync(permit::SyncWait(10s));
patient.sync(permit::UserCreate("alice"));
```

A call of this copy that can't wait, such as `remove`, throws a `std::logic_error`.

## Before you turn it on

- **Only the container** serves these calls. The cloud PDP does not, and the client gives the
  [logger](logging.md) a warning.
- **The environment** is always that of the API key that the container has. The setting `scope` does
  not apply. On a client from `with_scope`, these calls throw a `std::logic_error`, because the PDP
  would change the wrong environment. Use a client without `facts_via_pdp` for another one.
- **Several values in a filter** need a container of version 0.9.17 or later. An older one uses
  only the last value, and the call gives no error: a list of the role assignments of two users then
  has only those of the second. This is about `users`, `roles` and `tenants` of
  `role_assignments`, and `search` of `resource_instances`. With an older container, make one call
  for each value.
- **Keys.** These calls also refuse a key that has a `\`, `?` or `#`, that has a percent escape such
  as `%20`, or that ends with a semicolon. They throw a `std::invalid_argument` and send nothing.
  Without `facts_via_pdp`, the client takes them.
- **Other PDPs.** The writes that wait reach the container, and others with the same PDP
  configuration. Except for the removal of a role, Permit does not send them to PDPs of the
  environment with another configuration. Those can use the old data until they read all their data
  again. If you have such PDPs, leave `facts_via_pdp` off.
- **The PDP must run.** If it can't be reached, these calls throw a `permit::ConnectionError`, also
  while the Permit API is there.
