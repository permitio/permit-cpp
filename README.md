# Permit.io C++ SDK

Use the C++ SDK to check whether a user may do an action on a resource. The client asks your Permit
policy decision point (PDP) for each decision. It can also save users, assign roles and manage the
rest of your environment through the Permit API.

[Install](#install) · [First check](#check-your-first-permission) ·
[Permission checks](#permission-checks) · [Failures](#when-a-call-fails) ·
[Users and roles](#users-and-roles) · [Settings](#settings) · [Threads](#threads-and-processes) ·
[Examples](#examples) · [API reference][reference] · [Changelog](CHANGELOG.md) ·
[Migration guide](MIGRATION.md)

| Guide | Read it to |
| --- | --- |
| [Getting started](docs/getting-started.md) | Go from an empty folder to a program that protects something |
| [Permission checks](docs/checks.md) | Check one object or many, and ask who may do what |
| [Users and roles](docs/users-and-roles.md) | Save users, assign roles, and set up a policy in code |
| [Errors, time limits and repeats](docs/errors.md) | Decide what your application does when a call fails |
| [Settings](docs/settings.md) | Set addresses, limits, the scope, proxies and certificates |
| [Lists](docs/lists.md) | Read one page of a list, or all of it |
| [Null and not set](docs/null-and-not-set.md) | Clear a value, or leave it as it is |
| [Logging](docs/logging.md) | See each request, and keep secrets out of your log |
| [Facts through the PDP](docs/facts-through-the-pdp.md) | See a change in the next check |

## Install

The SDK is a static library. It needs a compiler for C++17, CMake 3.22 or later, and libcurl 7.87.0
or later. [Supported systems](#supported-systems) names the ones that are tested.

This page describes version 1.0.0. As soon as this version is on the [releases page][releases], add
it to your `CMakeLists.txt`. This is a whole file for a program with one source file:

```cmake
cmake_minimum_required(VERSION 3.22...4.4)
project(my_app LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
  Permit
  URL https://github.com/permitio/permit-cpp/releases/download/v1.0.0/permit-cpp-1.0.0.tar.gz
  URL_HASH SHA256=<CHECKSUM>)
FetchContent_MakeAvailable(Permit)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE Permit::Permit)
```

Replace `<CHECKSUM>` with the SHA-256 of the archive, which is in the file `SHA256SUMS` of the
release. CMake then refuses any other file. [Verify a release](SECURITY.md#verify-a-release) shows
how to check who built it.

If you use the old client of this repository for Qt, follow the [migration guide](MIGRATION.md).

### libcurl

| System | How to get libcurl |
| --- | --- |
| Ubuntu 24.04 or later, Debian 12 or later | `apt install libcurl4-openssl-dev` |
| Alpine | `apk add curl-dev` |
| macOS | It is there already, as a part of Xcode. |
| Windows | [vcpkg](#vcpkg) |
| Ubuntu 22.04, Red Hat Enterprise Linux 9 and Rocky Linux 9 | The one of the system is too old. Use [vcpkg](#vcpkg), or build libcurl from its [source][curl]. |

For your own build of libcurl, use the options `--with-openssl` and `--enable-threaded-resolver`.
Then give CMake its folder with `-DCMAKE_PREFIX_PATH=/path/to/libcurl`.

### vcpkg

This repository is also a [registry of vcpkg][registries] with the port `permitio-permit-cpp`. vcpkg
builds libcurl too. As soon as version 1.0.0 is in the registry:

1. Name the registry in `vcpkg-configuration.json`, next to your `vcpkg.json`. The baseline is the
   full SHA of the newest commit on the branch [`main`][commits]:

   ```json
   {
     "registries": [
       {
         "kind": "git",
         "repository": "https://github.com/permitio/permit-cpp",
         "baseline": "<COMMIT OF PERMIT-CPP>",
         "packages": ["permitio-permit-cpp"]
       }
     ]
   }
   ```

2. Add the port to `vcpkg.json`. The baseline here is a commit of [vcpkg][vcpkg] itself, for all
   other ports. Keep the one that you have:

   ```json
   {
     "dependencies": ["permitio-permit-cpp"],
     "builtin-baseline": "<COMMIT OF VCPKG>"
   }
   ```

3. Find the package in `CMakeLists.txt`, in place of `FetchContent`:

   ```cmake
   find_package(Permit 1.0 REQUIRED)
   target_link_libraries(my_app PRIVATE Permit::Permit)
   ```

4. Give CMake the file of vcpkg:
   `cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake`.

## Check your first permission

**1. Say who may do what.** In the [Permit dashboard][dashboard], create a resource `document` with
an action `read`, and a role `viewer` that may do it. Create a user with the key `alice`, and give
this user the role in the tenant `default`.

**2. Set the API key.** Copy the API key of the environment from the dashboard. It is a secret, so
keep it on your server and out of your code:

```sh
export PERMIT_API_KEY='<the API key>'
```

**3. Start a PDP.** It runs next to your application, and holds a copy of your policy and data:

```sh
docker run --detach --publish 127.0.0.1:7766:7000 \
  --env PDP_API_KEY="$PERMIT_API_KEY" permitio/pdp-v2:latest
```

It needs some seconds to load them, and a check before that fails. To try the SDK without Docker,
run `export PERMIT_PDP_URL=https://cloudpdp.api.permit.io` instead. This PDP
[does less](#choose-a-pdp).

**4. Ask for a decision.** Save this as `main.cpp`, next to the `CMakeLists.txt` from
[Install](#install):

```cpp
#include <exception>
#include <iostream>

#include <permit/permit.h>

int main() {
  try {
    const permit::Client client;
    const bool allowed = client.check("alice", "read", "document");
    std::cout << (allowed ? "Allowed" : "Denied") << '\n';
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
```

**5. Build and run it:**

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/my_app
```

It prints `Allowed`. Take the role from the user, and it prints `Denied` as soon as the PDP has the
change. If it prints an error, see [what to look at](docs/getting-started.md#if-it-does-not-work).

`permit::Client` reads the API key from `PERMIT_API_KEY`, and looks for the PDP at
`http://localhost:7766` if `PERMIT_PDP_URL` is not set. You can also set both in code, for example
if the key comes from a store of secrets:

```cpp
permit::Client make_client(const std::string& api_key) {
  permit::ClientOptions options;
  options.api_key = api_key;
  options.pdp_url = "http://localhost:7766";
  return permit::Client(options);
}
```

In an application, create one client in `main` and keep it, because it holds the connections. Take
the key of the user from the session that you authenticated, and not from the request.

## Permission checks

`check` returns `true` or `false`. A user is a key or a `permit::User`, and a resource is a text or
a `permit::Resource`:

```cpp
permit::User alice("alice");
alice.attributes = {{"department", "finance"}};

permit::Resource report("document", "report-7");
report.tenant = "acme";

if (client.check(alice, "read", report, {{"ip", "192.0.2.7"}})) {
  std::cout << "Alice may read the report\n";
}
```

| Question | Method |
| --- | --- |
| May the user do this? | `check` |
| Which of these checks pass? | `bulk_check` |
| Which objects of my list may the user see? | `filter_objects` |
| What may the user do, on which objects? | `get_user_permissions` |
| In which tenants does the user have a role? | `get_user_tenants` |
| In which tenants may the user do this? | `check_in_all_tenants` |
| Who may do this? | `get_authorized_users` |
| May the user send this HTTP request? | `check_url` |
| Which role assignments does the PDP hold? | `get_local_role_assignments` |
| The same kinds of questions in the terms of AuthZEN | `auth_zen` |

**Always name the tenant** if your application has several. A resource without a tenant is checked
in the default tenant of the client, which is `default`. [Permission checks](docs/checks.md) has a
sample for each method, and [Decisions](docs/decisions.md) says how the client reads each reply.

## When a call fails

**Every call that fails throws an exception.** `false` always means that the PDP denied the action.
If the PDP can't be reached, or its reply is not a decision, `check` throws and does not return
`false`. Keep the data protected then. To treat a failed check as a denial, catch `permit::Error`:

```cpp
bool may_read(const permit::Client& client, const std::string& user,
              const permit::Resource& resource) {
  try {
    return client.check(user, "read", resource);
  } catch (const permit::Error& error) {
    std::cerr << "No access, because the check failed: " << error.what() << '\n';
    return false;
  }
}
```

A mistake in the call itself, such as a blank key, throws a `std::invalid_argument` and sends
nothing. It is no `permit::Error`, so a `catch` for failed calls does not hide it.

A call takes at most 30 seconds, with all of its attempts and waits. Set a shorter limit for the PDP
where a user waits for the check. The client repeats a failed request up to 3 times if that is safe:

```cpp
permit::ClientOptions options;
options.pdp_timeout = std::chrono::seconds(2);
options.retry.max_retries = 2;
const permit::Client client(options);
```

[Errors, time limits and repeats](docs/errors.md) has every class of exception, and says what is
sent again.

## Users and roles

Save a user when they log in, and give them a role in a tenant:

```cpp
permit::UserCreate alice("alice");
alice.email = "alice@example.com";
alice.first_name = "Alice";
const permit::UserSyncResult result = client.users().sync(alice);
if (result.created) std::cout << "Welcome!\n";

permit::UserRoleCreate viewer("viewer");
viewer.tenant = "default";
client.users().assign_role("alice", viewer);
```

`sync` creates the user, or updates the one with the same key. The constructor of a request takes
what the API needs, and you set the other members by name. In an update, a member that you leave out
stays as it is, and `nullptr` clears it:

```cpp
permit::UserUpdate changes;
changes.first_name = "Ann";   // Changes the first name.
changes.last_name = nullptr;  // Clears the last name. The email stays as it is.
client.users().update("alice", changes);
```

`list` reads one page of a list, and `all` reads all pages in a loop:

```cpp
for (const permit::UserRead& user : client.users().all()) {
  std::cout << user.key << ": " << user.email.value_or("no email") << '\n';
}
```

The guides have more on [users and roles](docs/users-and-roles.md),
[null and not set](docs/null-and-not-set.md) and [lists](docs/lists.md). After a write, a check can
use the old data for a moment. If your application needs the change at once, send
[facts through the PDP](docs/facts-through-the-pdp.md).

## Settings

A setting in code wins over its environment variable, and an empty variable counts as not set:

| Member of `permit::ClientOptions` | Environment variable | Default |
| --- | --- | --- |
| `api_key` | `PERMIT_API_KEY` | None, required |
| `pdp_url` | `PERMIT_PDP_URL` | `http://localhost:7766` |
| `api_url` | `PERMIT_API_URL` | `https://api.permit.io` |

[Settings](docs/settings.md) has the others: time limits, repeats, the project and environment, the
default tenant, proxies and certificates. The client logs nothing until you set a
[logger](docs/logging.md).

## Threads and processes

- **Threads.** Many threads can use one client at the same time. Each call blocks its thread until
  it has the reply or its time is over, and has a connection of its own while it runs. A copy of a
  client is another name for the same one.
- **Closing.** The connections close with the last copy of the client. `client.close()` closes them
  earlier, and ends the calls that are running in other threads. A later call throws a
  `std::logic_error`.
- **Fork.** A client does not work in the child after a `fork()`. Create a client in the child.

[The HTTP client](docs/http-client.md) has more about connections, limits and load.

## Tests of your application

Put the questions of your application behind a small interface. Your tests then need no PDP:

```cpp
class Access {
 public:
  virtual ~Access() = default;
  virtual bool may_read(const std::string& user, const std::string& report) const = 0;
};

// Asks Permit. Without a decision there is no access.
class PermitAccess final : public Access {
 public:
  explicit PermitAccess(permit::Client client) : client_(std::move(client)) {}

  bool may_read(const std::string& user, const std::string& report) const override {
    permit::Resource resource("document", report);
    resource.tenant = "acme";
    try {
      return client_.check(user, "read", resource);
    } catch (const permit::Error& error) {
      std::cerr << error.what() << '\n';
      return false;
    }
  }

 private:
  permit::Client client_;
};

// Gives the answer that a test needs.
class FixedAccess final : public Access {
 public:
  explicit FixedAccess(bool answer) : answer_(answer) {}
  bool may_read(const std::string&, const std::string&) const override { return answer_; }

 private:
  bool answer_;
};
```

To test `PermitAccess` too, set `pdp_url` to a local HTTP server that answers `{"allow": true}`.

## Examples

The client has a method for each part of the API, and each has a short program to start from. The
tests of this repository run these programs against a local server that stands in for Permit.
[check.cpp](examples/check.cpp) shows a permission check that fails safely.

| | Methods, each with its example |
| --- | --- |
| People | [`users`](examples/users.cpp), [`tenants`](examples/tenants.cpp), [`role_assignments`](examples/role_assignments.cpp), [`groups`](examples/groups.cpp), [`user_invites`](examples/user_invites.cpp), [`user_attributes`](examples/user_attributes.cpp) |
| Objects | [`resource_instances`](examples/resource_instances.cpp), [`relationship_tuples`](examples/relationship_tuples.cpp) |
| Policy | [`resources`](examples/resources.cpp), [`resource_actions`](examples/resource_actions.cpp), [`resource_action_groups`](examples/resource_action_groups.cpp), [`resource_attributes`](examples/resource_attributes.cpp), [`resource_relations`](examples/resource_relations.cpp), [`roles`](examples/roles.cpp), [`resource_roles`](examples/resource_roles.cpp), [`condition_sets`](examples/condition_sets.cpp), [`condition_set_rules`](examples/condition_set_rules.cpp), [`policy_guards`](examples/policy_guards.cpp) |
| Account | [`projects`](examples/projects.cpp), [`environments`](examples/environments.cpp), [`api_keys`](examples/api_keys.cpp) |
| PDPs | [`auth_zen`](examples/auth_zen.cpp), [`audit_logs`](examples/audit_logs.cpp), [`pdps`](examples/pdps.cpp), [`proxy_configs`](examples/proxy_configs.cpp) |
| Permit Elements | [`elements`](examples/elements.cpp), [`elements_configs`](examples/elements_configs.cpp), [`access_requests`](examples/access_requests.cpp) |

Some parts are early access: the API may change, and this client with it, also in a minor release.
These are `policy_guards`, `access_requests`, `elements_configs`, `elements` apart from `login_as`,
and the calls of `groups` that list the users, roles, children or parents of a group.

## Choose a PDP

The PDP container runs next to your application. The cloud PDP, `https://cloudpdp.api.permit.io`,
needs no setup and does less:

| | Container | Cloud PDP |
| --- | --- | --- |
| `check`, `bulk_check`, `filter_objects`, `get_user_permissions`, `get_user_tenants`, `get_authorized_users`, `auth_zen` | Yes | Yes |
| `check_in_all_tenants`, `check_url`, `get_local_role_assignments`, `get_all_local_role_assignments` | Yes | No. They throw a `permit::NotFoundError`. |
| Attribute-based rules (ABAC) | Yes | **No, and the reply does not say so.** A check then ignores these rules. |
| `facts_via_pdp` and `wait_for_sync` | Yes | No. The client gives the logger a warning when you create it. |

The container needs the API key of the same environment as your client. Use `https:` for a PDP on
another machine, because each request holds the API key. The [PDP guide][pdp] shows how to run it in
production.

## Supported systems

These are tested for each release:

| System | Compilers |
| --- | --- |
| Ubuntu 22.04, 24.04 and 26.04 | GCC 11, 13 and 16, Clang 14, 18 and 23 |
| Debian 12 and 13, Rocky Linux 9, Alpine 3.23 | GCC of the system |
| macOS 15 and 26 | Apple Clang of Xcode 16.4 or later |
| Windows Server 2022 and 2025, Windows 11 on Arm | Visual Studio 2022 and 2026 |

Red Hat Enterprise Linux 8 is not supported.

### Compatibility

- **Versions.** Code that compiles with 1.0.0 compiles with every later 1.x, apart from the
  [early access](#examples) parts. The binary interface can change in each version, so build the SDK
  and your application with the same compiler and the same standard library.
- **Exceptions.** The SDK needs them. `-fno-exceptions` is not supported.
- **Members by name.** Set the members of settings, filters and requests by name. In C++20,
  `ClientOptions`, `RetryPolicy` and the options of a list also take designated initializers. A new
  version can add members, so a list of values in braces by position is safe only for a struct with a
  constructor.
- **Global objects.** A client that is a global object throws before `main` if a setting is missing.
  Create it in `main`.
- **libcurl without `threadsafe`.** The last line of `curl --version` shows this word. Without it,
  create the first client before other threads start.
- **A macro with the name `check`.** Some engines have one, such as Unreal Engine. Include the
  headers of the SDK before those of the engine, and write `(client.check)(...)`.
- **SIGPIPE.** The SDK does not change how your program handles signals. A server process on Linux
  should ignore this one, with `std::signal(SIGPIPE, SIG_IGN)`.
- **Certificates on macOS.** With the libcurl of macOS, `ca_file` adds certificates to those of the
  system. Everywhere else it takes their place.

## Help

- The [API reference][reference] describes every class and method.
- Read the [Permit documentation][docs], or [report a bug][issues]. Report a security issue
  [privately](SECURITY.md).
- To change the SDK, see [Contributing](CONTRIBUTING.md).

Licensed under [Apache 2.0](LICENSE).

[commits]: https://github.com/permitio/permit-cpp/commits/main
[curl]: https://curl.se/download.html
[dashboard]: https://app.permit.io/
[docs]: https://docs.permit.io/
[issues]: https://github.com/permitio/permit-cpp/issues
[pdp]: https://docs.permit.io/how-to/deploy/deploy-to-production/
[reference]: https://permitio.github.io/permit-cpp/
[registries]: https://learn.microsoft.com/vcpkg/maintainers/registries
[releases]: https://github.com/permitio/permit-cpp/releases
[vcpkg]: https://github.com/microsoft/vcpkg
