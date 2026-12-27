# Null and not set

A field of a request can have a value, be null, or not be there. The three do different things, so
the SDK keeps them apart. In the samples, `client` is a `permit::Client`, and the code includes
`<permit/permit.h>`.

## In a request

```cpp
permit::UserUpdate changes;
changes.first_name = "Ann";   // A value: it is stored.
changes.last_name = nullptr;  // Null: what is stored is cleared.
client.users().update("alice", changes);  // The email is not set, so it stays as it is.
```

| You write | It is sent as | What an update does |
| --- | --- | --- |
| Nothing, or `changes.email.reset()` | It is not sent. | The stored value stays. |
| `changes.email = "alice@example.com"` | The value | The value is stored. |
| `changes.email = nullptr` | `null` | The stored value is cleared. |
| `changes.attributes = permit::JsonObject{}` | An empty object | All attributes are taken away. |

- **`nullptr` compiles only where the API can clear the field.** Such a member is a
  `permit::ClearableField`, and the others are a `permit::Field`. The doc of each member says it
  too.
- **`changes.email = {}` does not compile**, because it could mean an empty value or none.
- **An empty list, object or text is a value.** It is sent, and replaces what is stored. A role with
  an empty `permissions` has no permissions afterwards.
- **A tenant and a resource instance can't be blank** in a request that gives or takes away a role,
  and in an invite. The call throws a `std::invalid_argument` and sends nothing, because a role
  without its object would be a role in the whole tenant. The doc of such a member says it.
- **`is_set()`, `is_null()` and `value()`** say what a field holds.

A few requests have a field that the API always needs, and that can be null, such as those of
`permit::UserInviteUpdate`. Give each of them a value or `nullptr`. The call otherwise throws a
`std::invalid_argument`, and sends nothing.

### A value that may be missing

A `std::optional` does not go into a field by itself, because nothing says whether its empty state
means "clear it" or "leave it". Say what you want:

```cpp
const std::optional<std::string> email;  // From a form: the user left it empty.

permit::UserUpdate keep;
if (email) keep.email = *email;  // Without an email, the old one stays.

permit::UserUpdate clear;
if (email) {
  clear.email = *email;
} else {
  clear.email = nullptr;  // Without an email, the old one goes.
}

std::cout << keep.email.is_set() << ' ' << clear.email.is_null() << '\n';
```

## In a reply

A field that the API can leave out is a `std::optional`. It is empty if the field was null or not
there:

```cpp
const permit::UserRead alice = client.users().get("alice");
std::cout << alice.email.value_or("no email") << '\n';
```

This is so for a list and an object too. `permissions` and `extended_roles` of a
`permit::RoleRead` can be missing, and so can `attributes` and `roles` of a
`permit::ResourceRead`. Take an empty one instead before you loop over it:

```cpp
const permit::RoleRead editor = client.roles().get("editor");
const auto permissions = editor.permissions.value_or(std::vector<std::string>{});
std::cout << permissions.size() << " permissions\n";
```

A list or an object that is not a `std::optional`, such as `roles` of a `permit::UserRead`, is
empty if there is nothing in it, so you can always loop over it.

## In a filter

`std::nullopt` does not filter, and is what each filter has at the start. A filter that is an empty
list or a blank text throws a `std::invalid_argument`. So a lookup of yours that found nothing never
lists everything. [Lists](lists.md#filters) has a sample.

## In attributes

An attribute can be null. That is a value like any other: the attribute is there, and has the value
null:

```cpp
permit::UserCreate alice("alice");
alice.attributes = {{"manager", nullptr}, {"level", 3}};
client.users().sync(alice);
```

To take an attribute away, send all the others without it. New attributes replace all old ones.
