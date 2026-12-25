# Getting started

This guide goes from an empty folder to a program that shows a report only to a user who may read
it. You need no knowledge of Permit. The quick version is in the
[README](../README.md#check-your-first-permission).

## The idea

Your application does not decide by itself who may do what. It asks a question, such as "may alice
read report-7?", and gets the answer yes or no. The rules are in Permit, where you can change them
without a new version of your application.

| Word | Meaning | In this guide |
| --- | --- | --- |
| User | Somebody or something that acts, with a key that your application chooses | `alice` |
| Action | What a user can do | `read` |
| Resource | What the user does it to: a type, or one object of the type | `document`, `document:report-7` |
| Tenant | A customer or a team of your application, whose data is separate from that of others. A new environment has one with the key `default`. | `default` |
| Role | A set of permissions. A user has it in a tenant or on one object. | `viewer` |
| Environment | A policy and data of its own, such as one for tests and one for production | The first one of your account |
| PDP | The policy decision point: the server that answers the questions of one environment. You run it next to your application. | A container |
| Permit API | The service where you change users, roles and rules. Permit runs it. | |

A check goes to the PDP and not to the Permit API. With a PDP next to your application it is fast,
and it still works while Permit can't be reached.

## 1. Make the project

Make a folder with the `CMakeLists.txt` from [Install](../README.md#install), and save this next to
it as `main.cpp`:

```cpp
#include <exception>
#include <iostream>
#include <string>

#include <permit/permit.h>

void show_report(const permit::Client& client, const std::string& user, const std::string& key) {
  permit::Resource report("document", key);
  report.tenant = "default";

  if (client.check(user, "read", report)) {
    std::cout << user << " reads " << key << '\n';
  } else {
    std::cout << user << " may not read " << key << '\n';
  }
}

int main() {
  try {
    const permit::Client client;
    show_report(client, "alice", "report-7");
    show_report(client, "bob", "report-7");
  } catch (const std::exception& error) {
    // There is no decision, so nobody sees a report.
    std::cerr << error.what() << '\n';
    return 1;
  }
}
```

`check` has three outcomes, and your code has to handle each of them:

| Outcome | Meaning | What a server can do |
| --- | --- | --- |
| `true` | The PDP allows the action. | Go on |
| `false` | The PDP denies the action. | Answer with status 403 |
| An exception | There is no decision. | Give no access, and answer with status 503 |

## 2. Get an API key

Sign in to the [Permit dashboard][dashboard], and copy the API key of your environment. Then set it
in your terminal:

```sh
export PERMIT_API_KEY='<the API key>'
```

Whoever has this key can change your policy. Keep it on your server, out of your code, and out of
any program that you give to users.

## 3. Create the policy

You can create a resource, a role and a user in the dashboard, or with a second program. This one
does the same as the first step in the README. Save it as `setup.cpp`, and add
`add_executable(setup setup.cpp)` and `target_link_libraries(setup PRIVATE Permit::Permit)` to
`CMakeLists.txt`:

```cpp
#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include <permit/permit.h>

int main() {
  try {
    const permit::Client client;

    std::map<std::string, permit::ActionBlockEditable> actions;
    actions["read"].name = "Read";
    client.resources().create(permit::ResourceCreate("document", "Document", actions));

    permit::RoleCreate viewer("viewer", "Viewer");
    viewer.permissions = std::vector<std::string>{"document:read"};
    client.roles().create(viewer);

    client.users().sync(permit::UserCreate("alice"));
    permit::UserRoleCreate role("viewer");
    role.tenant = "default";
    client.users().assign_role("alice", role);
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
```

Run it once. A second run throws a `permit::ConflictError`, because the resource is there already.

## 4. Start a PDP

```sh
docker run --detach --publish 127.0.0.1:7766:7000 \
  --env PDP_API_KEY="$PERMIT_API_KEY" permitio/pdp-v2:latest
```

The PDP loads your policy and data, and then gets each change from Permit. The first load takes some
seconds, and a check before that throws.

Without Docker, use the PDP that Permit runs. It
[does less than the container](../README.md#choose-a-pdp):

```sh
export PERMIT_PDP_URL=https://cloudpdp.api.permit.io
```

## 5. Build and run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/my_app
```

It prints:

```text
alice reads report-7
bob may not read report-7
```

With Visual Studio, run `cmake --build build --config Release`. The program is then
`build\Release\my_app.exe`.

Permit does not know `bob`, and the PDP denies what no rule allows. Now give `bob` the role `viewer`
in the dashboard, and run the program again after a moment. The answer changes, and your code stays
the same. Each check is also in the audit log of the dashboard.

## If it does not work

The text of each exception says what to look at. These are the usual ones:

| Text | Reason |
| --- | --- |
| `There is no API key` | `PERMIT_API_KEY` is not set in this terminal. |
| `check: no reply from the PDP at http://localhost:7766` | The container does not run, or it has another port. In a container, `localhost` is that container. Set `PERMIT_PDP_URL` to a name that it can reach. |
| `check: status 403` | The PDP runs with another API key than your program. |
| `check: status 500` | The PDP has not loaded its policy yet. Wait some seconds, or look at the log of the container. |

If the answer is `Denied` and you expect the other one, compare the key of the user, the tenant and
the resource with the dashboard. A user has a role in one tenant, and not in the others. After a
change, the PDP needs a moment to get it.

CMake says `Found unsuitable version` for `CURL` if your libcurl is too old. See
[libcurl](../README.md#libcurl).

## Next

- [Permission checks](checks.md): attributes, lists of objects, and other questions.
- [Users and roles](users-and-roles.md): save your users when they log in.
- [Errors, time limits and repeats](errors.md): what to do if a call fails.
- [Settings](settings.md): one client for your application, and what you can set.

[dashboard]: https://app.permit.io/
