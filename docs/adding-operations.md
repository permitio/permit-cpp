# Add an API operation

`api-specs/ir.json` describes every operation of the API that the SDK has: its service and method,
its arguments, its route, and the texts for its documentation. This page shows how to write one, with
the service `users` as the example.

| File | Contents |
| --- | --- |
| `include/permit/services/users.h` | The service with its documentation |
| `src/services/users.cpp` | One short function for each method |
| `tests/services/users_test.cpp` | Tests of the rules that the wire cases do not cover |
| `tests/conformance/users.cpp` | Lets the wire cases call the service |
| `examples/users.cpp` | An example that a reader can start |

A new service also needs its name in the `CMakeLists.txt` of `src/services`, `tests/services`,
`tests/conformance` and `examples`, a method of `Client`, its header in `<permit/permit.h>`, and its
line in `tests/conformance/calls.h` and `calls.cpp`.

## The service

The header declares the method:

```cpp
class UsersService {
 public:
  /// Returns a user. Throws NotFoundError if there is no such user.
  [[nodiscard]] UserRead get(std::string_view user) const;
```

The source describes the request as a `Call`, and the `Caller` sends it:

```cpp
UserRead UsersService::get(std::string_view user) const {
  return api_->read<UserRead>(Call::fact(routes::get_user, {user}));
}

UserRead UsersService::create(const UserCreate& user) const {
  Call call = Call::fact(routes::create_user);
  call.body = Codec<UserCreate>::write(user);
  return api_->read<UserRead>(call);
}

void UsersService::remove(std::string_view user) const {
  api_->run(Call::fact(routes::delete_user, {user}));
}
```

A list has two methods, which share the call:

```cpp
Page<UserRead> UsersService::list(const UserListOptions& options) const {
  return api_->list<UserRead>(list_call(options), detail::paging(options));
}

Paged<UserRead> UsersService::all(const UserListOptions& options) const {
  return api_->all<UserRead>(list_call(options), detail::paging(options));
}
```

`src/generated/routes.h` has a `Route` for each operation, and `src/generated/codecs.h` a `Codec` for
each model. Both come from `ir.json`: run `python3 api-specs/kit.py models` after a change of it, and
never edit them.

## Rules

- **Path.** Give the keys in the order of the path. Never put a key into a path yourself: the `Caller`
  refuses a blank key and encodes the others.

  | Call | For |
  | --- | --- |
  | `Call::fact` | The five services of [facts](#facts) |
  | `Call::in_scope` | A path with `{proj_id}/{env_id}`, which the scope of the client fills |
  | `Call::to_api` | Every other path. The keys then include the project and the environment. |
  | `Call::to_pdp` | The PDP. The scope does not apply there. |

- **Arguments.** A key is a `std::string_view`, and a model a `const` reference. The filters of a list
  are a struct with `page` and `per_page` first.
- **Query.** `call.query.add` leaves out a value that is not set. Use `add_key` for each filter that
  is a text, `add_keys` for several, `add_flag` for a `bool`, and `add_attributes` for the attributes
  of the user. `add_key` refuses a blank text and `add_keys` an empty list: a program that looked for
  a key and found none must not get everything. Use `add` for a text only if a blank one means
  something, as `role` of the users does.
- **Body.** The generated code refuses what `refuses` of a field in `ir.json` lists. It knows
  `blank` of a text. For another one, `kit.py models` stops, and the emitter needs code for it.
- **Reply.** `read` returns a model, a list or a map, and `run` ignores the body. A method that needs
  the status uses `send` and `decode`.
- **Pages.** `all` reads pages of 100. Give another number as its third argument only if the API takes
  larger pages.
- **Several requests.** Take one `deadline` for the whole method. The first request is `send`, and
  each further one `send_next`.
- **A closed client.** After `close()`, each call says that the client is closed, before it looks at
  an argument. The `Caller` does this first. A method that tests an argument itself, also with
  `call.query`, or that can return without a request, starts with `api_->require_open()`.
- **Errors.** Do not catch anything: the `Caller` turns each failure into a public exception. Throw
  `std::invalid_argument` only for what `refuses` of the operation in `ir.json` lists.
- **Credentials.** No exception, no log line and no `<<` may show one, also if the server sends it
  back. A token in place of the API key is `call.bearer`. A credential in the body, a header or the
  query goes to `call.secrets` too. Use `call.possible_secrets` for values that are mostly ordinary
  text: those with fewer than 8 characters stay in the message.
- **Documentation.** Say what the method returns, and what it throws that a caller can act on. A method
  that reads is `[[nodiscard]]`. A public header has no type of `src/`.

## Facts

Users, tenants, role assignments, resource instances and relationship tuples are facts. With
`ClientOptions::facts_via_pdp`, `Call::fact` sends them to the PDP container and not to the API. The
route has the path for both, so a method does not look at the setting.

These five services also have `wait_for_sync`. The PDP can wait for some writes only, and the route
knows which. Any other call of a service that waits throws `std::logic_error`. Say in the documentation
what the wait is for, if it is not for everything that the method changes.

## When to send again

The route also has the rule for a request that failed. It comes from `resend` in `ir.json`:

| Rule | Sent again after |
| --- | --- |
| `if_failed` | 429, 500, 502, 503, 504, a lost connection |
| `if_refused` | 429 |
| `if_failed_or_conflict` | The same as `if_failed`, and 409 |
| `never` | |

After a failure other than 429, `if_failed` also repeats a 409, because the server can still work on
the first request.

If one call needs another rule than its route, change the copy in the call: `call.route.resend`. Use
`if_failed` for a `POST` only if it reads, or if the server takes the same request a second time and
changes nothing more. This must also hold while the first request still runs. If you are not sure, use
`if_refused`.

## The wire cases

The files in `api-specs/conformance` have the requests and the results of every method, and the tests
of all Permit SDKs play the same ones. For a new method, add it to the file of the service:

```cpp
void add_users(Calls& calls) {
  calls.add("users.get", [](const Handle& handle, Arguments& args) {
    return users(handle).get(args.path("user_id"));
  });
  calls.add("users.create", [](const Handle& handle, Arguments& args) {
    return users(handle).create(args.body<UserCreate>());
  });
  calls.add("users.delete", [](const Handle& handle, Arguments& args) {
    users(handle).remove(args.path("user_id"));
  });
  calls.add_list(
      "users.list",
      [](const Handle& handle, Arguments& args) { return users(handle).list(list_options(args)); },
      [](const Handle& handle, Arguments& args) { return users(handle).all(list_options(args)); });
}
```

The names are those of `ir.json`: `users.get` is `service` and `method`, and `user_id` the `key` of
the argument. `Arguments` in `calls.h` reads each part of a case. An argument that the function does
not read makes the case fail, so a forgotten filter cannot stay unseen.

Include `generated/arguments.h` for the models of a request, and `generated/results.h` for those of a
reply. A type that has no model needs an `Argument<T>` or a `Returned<T>` in the file of the service.
`values.h` shows the form. `Argument<T>::read` throws `Unsupported("typed")` for a value that the type
cannot hold. The case is then skipped, which only cases with that reason allow.

One test for each service compares the names with `ir.json`, so it fails until every method is there.

## The test

Write a test in `tests/services` for a rule of the method that the wire cases do not have: an argument
that is refused, a request that is not sent again, a field that is null and one that is not set. Not
for each method, because the wire cases do that.

```cpp
TEST_F(UsersServiceTest, GetSendsTheKeyAsOneSegment) {
  server.then(200, user_json);
  const UserRead user = client.users().get("a|b");
  EXPECT_EQ(user.email, "a@example.com");
  EXPECT_EQ(server.only_request().line, "GET /v2/facts/p/e/users/a%7Cb");
}
```

## Before you commit

```sh
cmake --preset dev
cmake --build build/dev --target permit_tests permit_conformance
build/dev/tests/permit_tests --gtest_filter='UsersServiceTest.*'
python3 tests/conformance/run.py build/dev/tests/permit_conformance --gtest_filter='*/users_*:*/users'
clang-format -i src/services/users.cpp
python3 scripts/api_snapshot.py
```

`api_snapshot.py` writes the public headers to `api/permit-cpp.txt`. Commit this file with the header,
so that a reviewer sees each change of the public API.

In the filter, `*/users_*` are the wire cases of the service from all files, and `*/users` is the test
that compares the names. The name of a case is its ID with `_` for `.`, `/` and `-`, so that
`users.get/all` is `users_get_all`. The name of a service is the one of `ir.json`, such as
`roleAssignments`.

`run.py` starts the server that plays the API and the PDP, and compares the requests. It needs Python
3.11 and no other package. It never calls the network.
