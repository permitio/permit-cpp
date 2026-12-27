# Upgrade the C++ SDK

Version 1.0.0 is the first release of this SDK, and its public API is new. This guide is for code
that was written before it. Each change has an ID that stays the same, such as `CPP-1-01`.

| Your application uses | Read |
| --- | --- |
| The generated client for Qt 6, with the classes `OpenAPI::OAI*Api`. Its last change in this repository is commit [`136e661`][old]. | Everything |
| Requests to the PDP or the Permit API with Qt Network, libcurl or another HTTP library | [Changes that the compiler does not report](#changes-that-the-compiler-does-not-report), [CPP-1-20](#cpp-1-20--build-without-qt), [CPP-1-21](#cpp-1-21--one-client) and [From raw HTTP calls](#from-raw-http-calls) |

An agent can apply this guide with the [migration skill][skill].

## Before you start

1. Build the application as C++17 or later, with CMake 3.22 or later and with exceptions.
2. Make sure that a test covers each call to Permit: what it sends, what your code does with the
   result, and what happens if the call fails.
3. Read [the changes that the compiler does not report](#changes-that-the-compiler-does-not-report)
   first. Search your code for each of them.
4. Change the build file and all calls in one step. Both versions have the CMake package name
   `Permit`, so `find_package` finds only one of them.

The compiler then reports each line that still uses an old name.

The samples show the old code under "Before:" and the new code under "1.0:". The old samples use
these names:

| Name | Stands for |
| --- | --- |
| `users`, `roles` and others | Objects of `OpenAPI::OAIUsersApi`, `OpenAPI::OAIRolesApi` and so on, with an address and a key |
| `project`, `environment` | The keys or IDs that a call takes, each a `QString` |
| `app` | The `QCoreApplication`, whose event loop runs |

The new samples include `<permit/permit.h>`, and `client` is the client of
[CPP-1-21](#cpp-1-21--one-client).

## Changes that the compiler does not report

These changes concern code that you move correctly from an old call to a new one. Check each of
them.

### CPP-1-01 · A reply that is not what the call returns throws

In 1.0 a call returns only if the reply has everything that the call returns. An empty reply, a text
that is not JSON and a required field that is missing throw a `permit::UnexpectedResponseError`. So
a result is complete, and an empty list means that the API found nothing.

Take out the code that looks for an empty model. A field that the API can leave out is a
`std::optional`. Test those that you need. A fake server in a test has to send complete objects,
and not `{}`.

Before:

```cpp
QObject::connect(&users, &OpenAPI::OAIUsersApi::getUserSignal, &app,
                 [](const OpenAPI::OAIUserRead &user) {
                     if (user.getKey().isEmpty()) {
                         qWarning() << "Missing user key in the response.";
                         return;
                     }
                     qInfo() << user.getEmail();
                 });
users.getUser(project, environment, "alice");
```

1.0:

```cpp
try {
  const permit::UserRead user = client.users().get("alice");
  std::cout << user.email.value_or("no email") << '\n';
} catch (const permit::Error& error) {
  std::cerr << error.what() << '\n';
}
```

`permit::UnexpectedResponseError` is a `permit::Error`, so one `catch` handles it with the other
failures.

### CPP-1-02 · One time limit for a call, and repeats

In 1.0 each call has one limit of 30 seconds, for connecting, every attempt, the waits between them
and reading the reply. Before a call throws, the client sends the request again up to 3 times:

- After status 429 it does this for every request except `api_keys().rotate_secret`.
- After status 500, 502, 503 or 504 or a lost connection it does so only if sending twice is safe.
  That includes reads, deletes and checks, `users().sync`, assigning a role and creating a
  relationship tuple. It excludes any other `create`, and an `update`.
- It never does this when the time is over.

[What is sent again](docs/http-client.md#what-is-sent-again) has the complete rules. Take out your
own code that repeats a call, or turn the repeats of the client off with
`options.retry.max_retries = 0`.

Before:

```cpp
OpenAPI::OAIUsersApi users;
users.setTimeOut(5000);
```

1.0:

```cpp
permit::ClientOptions options;
options.timeout = std::chrono::seconds(5);
options.retry.max_retries = 1;
const permit::Client client(options);

const permit::Client quick = client.with_timeout(std::chrono::milliseconds(500));
```

The limits are durations of `std::chrono`. `pdp_timeout` sets another limit for checks, and
`api_timeout` one for the other calls. `with_timeout` returns a client with another limit, on the
same connections. A limit of 0 throws a `std::invalid_argument`, because every call has a limit.

A repeated `remove` of one object by its key succeeds if the object is not there any more, because
an earlier attempt can have removed it. Without such an attempt it throws a `permit::NotFoundError`.

A removal that takes a struct or a list does the same in both cases. Some throw a
`permit::NotFoundError`, such as `users().unassign_role`, `role_assignments().unassign`,
`condition_set_rules().remove` and `tenants().bulk_delete`. Others skip what is not there and
succeed, such as `users().bulk_delete` and `relationship_tuples().remove`. So a call that succeeds
does not tell you that something was removed.

### CPP-1-03 · An empty list is sent, and clears the field

In 1.0 every field of a request that you assign is sent, also an empty list, map, text or object. In
an update, an empty list takes away what is stored: a role with an empty `permissions` has no
permissions afterwards. A field that you don't assign keeps what is stored.

Look at each update that gets a list from a form, a file or a query. Assign the field only if the
list is what you want to store.

Before:

```cpp
QList<QString> permissions;
OpenAPI::OAIRoleUpdate changes;
changes.setName("Editor");
changes.setPermissions(permissions);
roles.updateRole(project, environment, "editor", changes);
```

1.0:

```cpp
std::vector<std::string> permissions;
permit::RoleUpdate changes;
changes.name = "Editor";
if (!permissions.empty()) changes.permissions = permissions;
client.roles().update("editor", changes);
```

This concerns `permissions` and `extended_roles` of a role, `actions` and `attributes` of a
resource, and `settings` of an Elements configuration. To take away all permissions, assign
`std::vector<std::string>{}`.

### CPP-1-04 · An enum keeps a value that the SDK does not know

In 1.0 an enum is a class that holds the text of the API, with the known values as constants. The
API can add a value. A reply then has this value, `is_known()` is false, and `value()` gives the
text. No constant means "not valid".

Look at each comparison with `INVALID_VALUE_OPENAPI_GENERATED` and at each `switch` over an enum.
Decide what your code does with a value that it does not know. A `switch` over the class does not
compile, so use comparisons.

Before:

```cpp
using Type = OpenAPI::OAIAttributeType::eOAIAttributeType;
const Type type = attribute.getType().getValue();
if (type == Type::INVALID_VALUE_OPENAPI_GENERATED) {
    return;
}
const bool isNumber = type == Type::NUMBER;
```

1.0:

```cpp
const permit::ResourceAttributeRead attribute = client.user_attributes().get("level");
if (!attribute.type.is_known()) {
  std::cerr << "unknown type " << attribute.type.value() << '\n';
}
const bool is_number = attribute.type == permit::AttributeType::number;
```

A request takes a constant or, for a value that this version does not know, a text:
`permit::AttributeType("new_type")`.

| Before | 1.0 |
| --- | --- |
| `OAIAttributeType`: `BOOL`, `NUMBER`, `STRING`, `TIME`, `ARRAY`, `JSON` | `AttributeType::bool_`, `AttributeType::number`, `AttributeType::string`, `AttributeType::time`, `AttributeType::array`, `AttributeType::json` |
| `OAIConditionSetType`: `USERSET`, `RESOURCESET` | `ConditionSetType::userset`, `ConditionSetType::resourceset` |
| `OAIElementsType`: `USER_MANAGEMENT`, `AUDIT_LOG`, `APPROVAL_FLOW` | `ElementsType::user_management`, `ElementsType::audit_log`, `ElementsType::approval_flow` |
| `OAIMemberAccessLevel`: `ADMIN`, `WRITE`, `READ` | `MemberAccessLevel::admin`, `MemberAccessLevel::write`, `MemberAccessLevel::read` |
| `OAIMemberAccessObj`: `ORG`, `PROJECT`, `ENV` | `ApiKeyObjectType::org`, `ApiKeyObjectType::project`, `ApiKeyObjectType::env` |
| `OAIAPIKeyOwnerType`: `PDP_CONFIG`, `MEMBER`, `ELEMENTS` | `ApiKeyOwnerType::pdp_config`, `ApiKeyOwnerType::member`, `ApiKeyOwnerType::elements` |

The name of a constant has a `_` at the end if it is a word of C++, such as `bool_`.

### CPP-1-05 · Environment variables set what the code does not

| Variable | Used if this setting has no value |
| --- | --- |
| `PERMIT_API_KEY` | `ClientOptions::api_key` |
| `PERMIT_API_URL` | `ClientOptions::api_url`. Without both, the address is `https://api.permit.io`. |
| `PERMIT_PDP_URL` | `ClientOptions::pdp_url`. Without both, the address is `http://localhost:7766`. |

Check that these variables hold the right values where the application runs, or set all three in the
code. An empty variable counts as not set. An empty text in the code throws a
`std::invalid_argument`.

The client does not read `PERMIT_PROJECT_ID`, `PERMIT_ENVIRONMENT_ID` and `PERMIT_USER_ID`, which
the sample of the old README had. See [CPP-1-23](#cpp-1-23--project-and-environment).

Before:

```cpp
OpenAPI::OAIUsersApi users;
users.setNewServerForAllOperations(QUrl(QStringLiteral("https://api.permit.io")));
users.setBearerToken(qEnvironmentVariable("PERMIT_API_KEY"));
```

1.0:

```cpp
const permit::Client client;
```

### CPP-1-06 · A call blocks its thread

In 1.0 a call returns when the reply is there, so it can hold its thread for as long as the time
limit. It needs no event loop. Don't make a call on the thread of a user interface or of an event
loop. One client can work in many threads at the same time.

Before:

```cpp
QObject::connect(&users, &OpenAPI::OAIUsersApi::getUserSignal, &app,
                 [](const OpenAPI::OAIUserRead &user) { qInfo() << user.getId(); });
users.getUser(project, environment, "alice");
```

1.0:

```cpp
std::future<permit::UserRead> pending = std::async(
    std::launch::async, [client] { return client.users().get("alice"); });
// Other work goes here.
std::cout << pending.get().id << '\n';
```

`get()` of the future waits for the reply, and throws what the call has thrown.

An application that goes on using Qt can take the module Qt Concurrent. Both functions at the end
run in the thread of `window`, a `QObject` with the methods `show` and `warn`. Qt puts an exception
that is no `QException` into a `QUnhandledException`, so take it out again to get the error of the
SDK:

In a Qt application:

```cpp
QtConcurrent::run([client] { return client.users().get("alice"); })
    .then(window, [window](const permit::UserRead &user) { window->show(user); })
    .onFailed(window, [window](const QUnhandledException &failure) {
        try {
            std::rethrow_exception(failure.exception());
        } catch (const std::exception &error) {
            window->warn(error.what());
        }
    });
```

The new calls run in parallel only in several threads. To ask the PDP several things at once, use
`client.bulk_check`, which sends one request. For many users, tenants, role assignments, resource
instances or relationship tuples, use the methods that start with `bulk`, such as
`users().bulk_create`.

### CPP-1-07 · Redirects and proxies

In 1.0 a redirect throws a `permit::UnexpectedResponseError`. Use the final address in
`ClientOptions::api_url` and `ClientOptions::pdp_url`.

The client does not know the proxy settings of Qt. Without `ClientOptions::proxy` it uses the proxy
that the variables `https_proxy` and `all_proxy` name, and only for `https:` URLs of other hosts. An
`http:` URL then connects directly. A PDP on `localhost`, `127.x.x.x` or `[::1]` is always reached
directly. If no reply comes, the error names the variable of the proxy, and never its value. See
[Proxies](docs/http-client.md#proxies).

Before:

```cpp
QNetworkAccessManager manager;
manager.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, "proxy.example.com", 8080));
users.setNetworkAccessManager(&manager);
```

1.0:

```cpp
permit::ClientOptions options;
options.proxy = "http://proxy.example.com:8080";
const permit::Client client(options);
```

### CPP-1-08 · A failure that nobody handles ends the program

In 1.0 every call that fails throws a `permit::Error`. If no function catches the exception, the
program ends. This also concerns calls whose failure the application does not need, and the thread
of a `std::thread`.

An exception must not leave a slot or an event handler of Qt. Catch it inside of the slot.

Before:

```cpp
QObject::connect(&users, &OpenAPI::OAIUsersApi::deleteUserSignal, &app,
                 [] { qInfo() << "The user is gone."; });
users.deleteUser(project, environment, "alice");
```

1.0:

```cpp
try {
  client.users().remove("alice");
  std::cout << "The user is gone.\n";
} catch (const permit::Error& error) {
  std::cerr << error.what() << '\n';
}
```

A `permit::Client` that is a global object throws before `main` if a setting is missing. Create it
in `main`, or in the constructor of a class.

If the block around a permission check catches an exception, it must not allow the action. `false`
always means that the PDP denied it.

### CPP-1-09 · Blank keys and blank filters throw

In 1.0 these values throw a `std::invalid_argument` before anything is sent:

| Value | Where |
| --- | --- |
| A blank key, action or tenant | In a check, and as an argument of a call to the Permit API |
| A blank tenant or resource instance | In each request that gives or takes away a role, such as `RoleAssignmentCreate::tenant`, and in an invite. For a role in the whole tenant, do not set the resource instance. |
| A key with a slash or a control character, and the keys `.` and `..` | As an argument of a call to the Permit API, and as the key in `users().sync`. Use the ID of the object. A check takes a key with a slash. |
| An empty list as a filter, such as `RoleAssignmentListOptions::users` | In `list`, `all` and `client.get_user_permissions` |
| A blank text as a filter, such as `UserListOptions::search` | In `list` and `all`. To list everything, do not set the filter. Only `role` of `users()` and `tenants()` can be empty: it lists the users without a role. |
| A page or a page size below 1 | In `list` and `all` |
| A text that is not UTF-8 | Everywhere. Convert a `QString` with `toStdString()`, and not with `toLocal8Bit()`. |
| An empty API key, and a URL with a user, a password, a query or a fragment | When you create the client |

This class is not a `permit::Error`, so a `catch` for failed calls does not handle it. Check values
that come from a request before you use them. If a list of keys is empty because nothing was found,
do not make the call.

Before:

```cpp
users.getUser(project, environment, key);
```

1.0:

```cpp
std::string key;
if (key.empty()) {
  std::cerr << "The request names no user.\n";
} else {
  std::cout << client.users().get(key).id << '\n';
}
```

A call after `client.close()`, and a call that needs a project or an environment that nobody gave,
throw a `std::logic_error`.

## Setup

### CPP-1-20 · Build without Qt

1.0 is a static library for C++17 that needs only libcurl 7.87.0 or later. It does not use Qt.

Before:

```cmake
cmake_minimum_required(VERSION 3.24)
project(my-app LANGUAGES CXX)
find_package(Permit CONFIG REQUIRED)
add_executable(my-app main.cpp)
target_link_libraries(my-app PRIVATE Permit::client)
```

1.0:

```cmake
cmake_minimum_required(VERSION 3.22)
project(my-app LANGUAGES CXX)
find_package(Permit 1.0 REQUIRED)
add_executable(my-app main.cpp)
target_link_libraries(my-app PRIVATE Permit::Permit)
```

1. Install the new version as the [README](README.md) says.
2. Write the version into `find_package`. The generated client has the same package name and no
   version, so CMake then does not take it.
3. Replace the target `Permit::client` with `Permit::Permit`, and the headers `OAI*.h` with
   `<permit/permit.h>`. With `add_subdirectory`, the old target can also have the name `client`. For
   shorter build times, include `<permit/client.h>` and the headers of the services that you use,
   such as `<permit/services/users.h>`.
4. If your own code uses Qt, find it with `find_package(Qt6 COMPONENTS ...)` in your build file. The
   package of the SDK does not bring it any more. Do the same for zlib.
5. Remove the generated client from the place where you installed it: the headers `OAI*.h` and the
   library `client`.
6. 1.0 has no file for qmake in place of `client/client.pri`. Install the SDK with CMake, and give
   qmake its folder of headers, its library `permit` and libcurl.

### CPP-1-21 · One client

In 1.0 the class `permit::Client` is the client for the PDP and for the Permit API. The groups of
calls are its methods.

Before:

```cpp
const QUrl server(QStringLiteral("https://api.permit.io"));

OpenAPI::OAIUsersApi users;
users.setNewServerForAllOperations(server);
users.setBearerToken(key);

OpenAPI::OAITenantsApi tenants;
tenants.setNewServerForAllOperations(server);
tenants.setBearerToken(key);
```

1.0:

```cpp
permit::ClientOptions options;
options.api_key = "your API key";
options.pdp_url = "http://localhost:7766";
const permit::Client client(options);

const permit::UsersService users = client.users();
const permit::TenantsService tenants = client.tenants();
```

Create one client for the application and share it, because it holds the connections. A copy is the
same client. [Settings](docs/settings.md) describes every member of `permit::ClientOptions`.

| Before | 1.0 |
| --- | --- |
| `setNewServerForAllOperations(url)` | `ClientOptions::api_url`. Leave it out for `https://api.permit.io`. |
| `setNewServer`, `addServerConfiguration`, `setServerIndex`, `setDefaultServerValue` | None. All calls to the Permit API use one address. |
| `setBearerToken(key)` | `ClientOptions::api_key` |
| `setApiKey`, `setUsername`, `setPassword` | None. The API key is the only credential. |
| `setTimeOut(ms)` | `ClientOptions::timeout`, see [CPP-1-02](#cpp-1-02--one-time-limit-for-a-call-and-repeats) |
| `setNetworkAccessManager(manager)` | `ClientOptions::proxy` for a proxy, see [CPP-1-07](#cpp-1-07--redirects-and-proxies) |
| `OAIHttpRequestWorker::sslDefaultConfiguration` | `ClientOptions::ca_file` for other certificates to trust. The client always checks the certificate. |
| `abortRequests()` | `client.close()`, which ends all calls. To end some of them, make them with a client from `client.with_timeout`, and close that one in another thread. |
| `addHeaders`, `enableRequestCompression`, `enableResponseCompression`, `setWorkingDirectory` | None |
| `OpenAPI::setDateTimeFormat` | None. See [CPP-1-24](#cpp-1-24--types). |

### CPP-1-22 · Results and exceptions in place of signals

In 1.0 a call returns its result, and throws if it fails. The code after a call runs after the
reply, so an order such as "first the resource, then the role" needs no signal.

Before:

```cpp
QEventLoop loop;
int status = 0;
QObject::connect(&users, &OpenAPI::OAIUsersApi::getUserSignal, &loop, &QEventLoop::quit);
QObject::connect(&users, &OpenAPI::OAIUsersApi::getUserSignalEFull, &loop,
                 [&](OpenAPI::OAIHttpRequestWorker *worker, QNetworkReply::NetworkError,
                     const QString &) {
                     status = worker->getHttpResponseCode();
                     loop.quit();
                 });
users.getUser(project, environment, "alice");
loop.exec();
```

1.0:

```cpp
try {
  const permit::UserRead user = client.users().get("alice");
  std::cout << user.id << '\n';
} catch (const permit::NotFoundError&) {
  std::cout << "There is no such user.\n";
} catch (const permit::ApiError& error) {
  std::cerr << "status " << error.status() << ": " << error.what() << '\n';
} catch (const permit::ConnectionError& error) {
  std::cerr << "no reply: " << error.what() << '\n';
}
```

| Before | 1.0 |
| --- | --- |
| `getUserSignal`, `getUserSignalFull` | The result of `users().get` |
| `getUserSignalE`, `getUserSignalEFull` for an error reply | `permit::ApiError`, or its subclass for the status |
| `getUserSignalE`, `getUserSignalEFull` for a call without a reply | `permit::ConnectionError`, or its subclass `permit::TimeoutError` |
| `worker->getHttpResponseCode()` | `ApiError::status` |
| The text of the error, `worker->error_str` | `error.what()`. It is for people and can change. |
| `worker->response` | `ApiError::details`, which has `ApiErrorDetails::code`, `ApiErrorDetails::detail` and `ApiErrorDetails::additional_info`. The raw body is not available. |
| `worker->getResponseHeaders()` | `ApiError::request_id`, and `ApiErrorDetails::retry_after` |
| `allPendingRequestsCompleted` | None. A call is complete when it returns. |

The subclasses of `permit::ApiError` are `permit::UnauthorizedError` (401), `permit::ForbiddenError`
(403), `permit::NotFoundError` (404), `permit::ConflictError` (409), `permit::ValidationError`
(422), `permit::RateLimitError` (429) and `permit::ServerError` (500 and above).
[Errors, time limits and repeats](docs/errors.md) has more about them.

### CPP-1-23 · Project and environment

In 1.0 the client looks up the project and the environment of the API key by itself, and no call
takes them as its first arguments. With `ClientOptions::scope` it does not have to ask.

Before:

```cpp
users.getUser(project, environment, "alice");
users.getUser(project, "staging", "alice");
```

1.0:

```cpp
const permit::UserRead user = client.users().get("alice");
const permit::UserRead in_staging =
    client.with_scope(permit::Scope("my-project", "staging")).users().get("alice");
```

- `client.get_scope()` returns the project and the environment, as `project` and `environment`. It
  has no organization. A reply has it, such as `UserRead::organization_id`.
- `client.with_scope` is only for calls to the Permit API. A check always uses the data of the
  environment that the PDP holds.
- The calls about projects and environments still name them: `projects()`, `environments()` and
  `api_keys().get_environment_key`.

The keys are all texts, so the compiler does not see a wrong order. These old calls have the project
and the environment in another place, or take further arguments:

| Before | 1.0 |
| --- | --- |
| `listTenantUsers(project, tenant, environment)` | `tenants().list_tenant_users(tenant)`. Take out the first and the third argument. |
| `deleteElementsConfig(config, project, environment)` | `elements_configs().remove(config)` |
| `updateElementsConfig(config, project, environment, update)` | `elements_configs().update(config, update)` |
| `createUserAttribute(project, environment, attribute, resource)` and the other calls of `OAIUserAttributesApi`, which take a resource at the end | `user_attributes().create(attribute)` |
| `deleteResourceAttribute(project, environment, resource, attribute, page, per_page)` | `resource_attributes().remove(resource, attribute)` |

## Calls and models

### CPP-1-24 · Types

| Before | 1.0 |
| --- | --- |
| `QString` | `std::string`, in UTF-8. Convert with `toStdString()` and `QString::fromStdString`. |
| `QList<T>` | `std::vector<T>` |
| `QMap<QString, T>` | `std::map<std::string, T>` |
| `QDateTime` | `permit::Timestamp`, a `std::chrono::time_point` in UTC with microseconds |
| `OAIObject` for attributes, conditions and settings | `permit::JsonObject`, a map from names to `permit::Json` |
| `qint32` in a reply | `std::int64_t` |
| `OptionalParam<T>` | A member of the options of a list, see [CPP-1-26](#cpp-1-26--lists) |

Before:

```cpp
OpenAPI::OAIUserCreate user;
user.setKey("alice");
user.setAttributes(OpenAPI::OAIObject(QStringLiteral(R"({"level": 3, "tags": ["a", "b"]})")));
const int level = stored.getAttributes().asJsonObject()["level"].toInt();
const QDateTime created = role.getCreatedAt();
```

1.0:

```cpp
permit::UserCreate user("alice");
user.attributes = {{"level", 3}, {"tags", permit::JsonArray{"a", "b"}}};

const permit::UserRead stored = client.users().get("alice");
const auto found = stored.attributes.find("level");
const std::int64_t level = found == stored.attributes.end() ? 0 : found->second.as_int64();

const permit::Timestamp created = client.roles().get("viewer").created_at;
const auto milliseconds =
    std::chrono::duration_cast<std::chrono::milliseconds>(created.time_since_epoch()).count();
```

- `QDateTime::fromMSecsSinceEpoch` makes a `QDateTime` of these milliseconds.
- A list or an object inside of the attributes needs its type, `permit::JsonArray` or
  `permit::JsonObject`. Braces alone do not compile there.
- `Json::parse` reads a JSON text, and `Json::as_object` gives the object in it. `Json::dump` writes
  the text.
- A method such as `Json::as_int64` throws a `std::logic_error` if the value has another type. Test
  it with `Json::type` first.

### CPP-1-25 · Models

In 1.0 a model is a plain struct in the namespace `permit`, without the `OAI` at the start of its
name. The constructor of a request takes the fields that the API needs. All others are members.

Before:

```cpp
OpenAPI::OAIUserCreate user;
user.setKey("alice");
user.setEmail("alice@example.com");
users.createUser(project, environment, user);

OpenAPI::OAIUserUpdate changes;
changes.setFirstName("Alice");
users.updateUser(project, environment, "alice", changes);
```

1.0:

```cpp
permit::UserCreate user("alice");
user.email = "alice@example.com";
const permit::UserRead created = client.users().create(user);
std::cout << created.email.value_or("no email") << '\n';

permit::UserUpdate changes;
changes.first_name = "Alice";
changes.last_name = nullptr;
client.users().update("alice", changes);
```

An update tells three things apart:

| In a `permit::UserUpdate` | Does |
| --- | --- |
| `changes.first_name = "Alice"` | Sets the first name |
| `changes.last_name = nullptr` | Clears the last name. It compiles only for a field that can be cleared. |
| Nothing, or `changes.email.reset()` | Keeps the email |

[Null and not set](docs/null-and-not-set.md) has more about this.

| Before | 1.0 |
| --- | --- |
| `user.getEmail()` | `user.email`. In a reply it is a `std::optional` if the API can leave it out. |
| `user.setEmail(email)` | `user.email = email` |
| `user.is_email_Set()` | `user.email.has_value()` in a reply, and `Field::is_set` in a request |
| `user.is_email_Valid()`, `user.isValid()` | None. A call throws if a reply is not valid. |
| `user.asJson()`, `user.asJsonObject()`, `user.fromJson(text)` | None. The names of the members are those of the API. |

A model can be printed with `<<`. The text is for logs only: it has `[REDACTED]` in place of names,
email addresses, attributes and credentials, and it is not JSON. Do not read values from it, also
not in a test.

A credential, such as `ApiKeyRead::secret` or `ElementsLogin::redirect_url`, is a `permit::Secret`.
It can't be printed. `Secret::reveal` gives the text. In a request, make one of your text, such as
`webhook.bearer_token = permit::Secret(token)`.

These models have another name:

| Before | 1.0 |
| --- | --- |
| `OAIAPIKeyCreate`, `OAIAPIKeyRead` | `permit::ApiKeyCreate`, `permit::ApiKeyRead` |
| `OAIAPIKeyOwnerType`, `OAIMemberAccessObj` | `permit::ApiKeyOwnerType`, `permit::ApiKeyObjectType` |
| `OAIAPIKeyScopeRead` | `permit::Scope` |
| `OAIAuditLog`, `OAIDetailedAuditLog` | `permit::AuditLogRead`, `permit::AuditLogDetailedRead` |
| `OAIUserObject`, `OAIActionObject`, `OAIResourceTypeObject`, `OAIResourceAttributes`, `OAITenantObject` | `permit::AuditLogUser`, `permit::AuditLogAction`, `permit::AuditLogResource`, `permit::AuditLogResourceAttribute`, `permit::AuditLogTenant` |
| `OAIOrganization_Object`, `OAIProject_Object`, `OAIEnvironment_Object`, `OAIPdp_Config_Object`, `OAIRaw_Data` in an audit log | `permit::JsonObject` |
| `OAIEmbeddedLoginRequestOutput` | `permit::ElementsLogin` |
| `OAIEnvironmentStats`, `OAIStatistics` | `permit::EnvironmentWithStatistics`, `permit::EnvironmentStatistics` |
| `OAIPDPConfigRead` | `permit::PdpConfigRead` |
| `QMap<QString, OAISettings>` for the settings of an Elements configuration | `permit::JsonObject` |
| `OAIWebhookCreate` | `permit::WebhookCreateWithElements` |
| `OAIPaginatedResult_UserRead_` and the others with this start | `permit::Page` |
| `OAIAddRolePermissions`, `OAIRemoveRolePermissions` | `std::vector<std::string>` |

These fields have another name, or are not there:

| Before | 1.0 |
| --- | --- |
| `extends` of a role | `RoleRead::extended_roles`, and the same in `permit::RoleCreate`, `permit::RoleUpdate` and the models of a resource role |
| `env_id`, `org_id` of an audit log | `AuditLogRead::environment_id`, `AuditLogRead::organization_id` |
| `reason` of an audit log | None |
| `resource_id` of a condition set, an `OAIResource_Id` | `ConditionSetCreate::resource_id`, a text: the key or the ID of the resource |
| `autogenerated` of a condition set | None |
| `created_by_member` of an API key | None |
| `client_secret` of a PDP configuration | None |

### CPP-1-26 · Lists

In 1.0 `list` returns one page, and `all` reads every page. The filters are the members of a struct
such as `permit::UserListOptions`. See also [Lists](docs/lists.md).

Before:

```cpp
int page = 1;
QObject::connect(&users, &OpenAPI::OAIUsersApi::listUsersSignal, &app,
                 [&](const OpenAPI::OAIPaginatedResult_UserRead_ &result) {
                     for (const auto &user : result.getData()) {
                         qInfo() << user.getKey();
                     }
                     if (!result.getData().isEmpty()) {
                         users.listUsers(project, environment, "ali", ++page, 100);
                     }
                 });
users.listUsers(project, environment, "ali", page, 100);
```

1.0:

```cpp
permit::UserListOptions options;
options.search = "ali";
for (const permit::UserRead& user : client.users().all(options)) {
  std::cout << user.key << '\n';
}

options.per_page = 50;
const permit::Page<permit::UserRead> page = client.users().list(options);
const std::int64_t total = page.total_count.value_or(0);
for (const permit::UserRead& user : page.items) std::cout << user.key << '\n';
```

| Before | 1.0 |
| --- | --- |
| `getData()` | `page.items` |
| `getTotalCount()`, `getPageCount()` | `page.total_count` and `page.page_count`. They have no value for a list whose reply has no counts. |
| A `QList`, such as from `listRoles` | A `permit::Page` |
| A loop that counts up the page | A loop over `users().all()`. Each step of the loop can send a request and throw. |

- A page has 30 items if you don't set `per_page`. Look for an old call without a page size, and use
  `all` if the code needs every item.
- `all` reads until a page is empty, so it sends one request more than there are pages. A fake
  server in a test has to answer `page=2` with an empty list.

The filters:

| Before | 1.0 |
| --- | --- |
| `search` of `listUsers`, `listTenants` and `listTenantUsers` | `UserListOptions::search`, `TenantListOptions::search`, `TenantUserListOptions::search` |
| `include_built_in` of `listResources` | `ResourceListOptions::include_built_in` |
| `type` of `listConditionSets` | `ConditionSetListOptions::type` |
| `user_set`, `permission`, `resource_set` of `listSetPermissions` | `ConditionSetRuleListOptions::user_set`, `ConditionSetRuleListOptions::permission`, `ConditionSetRuleListOptions::resource_set` |
| `user`, `role`, `tenant` of `listRoleAssignments` | `RoleAssignmentListOptions::users`, `RoleAssignmentListOptions::roles`, `RoleAssignmentListOptions::tenants`, each a list |
| `pdp_id`, `users`, `decision`, `resources`, `tenant`, `action` of `listAuditLogs` | `AuditLogListOptions::pdp_id`, `AuditLogListOptions::users`, `AuditLogListOptions::decision`, `AuditLogListOptions::resources`, `AuditLogListOptions::tenant`, `AuditLogListOptions::action` |
| `timestamp_from`, `timestamp_to` of `listAuditLogs`, in seconds | `AuditLogListOptions::from`, `AuditLogListOptions::to`, each a `permit::Timestamp`. One of them is enough. |

### CPP-1-27 · Calls to the Permit API

Each class `OpenAPI::OAI*Api` is a method of the client. `createX`, `getX`, `updateX` and `deleteX`
are `create`, `get`, `update` and `remove`, and `listXs` is `list` for one page and `all` for all of
them. For example, `getProject` of `OAIProjectsApi` is `projects().get`. The table names the methods
with another name.

| Before | 1.0 | Other names |
| --- | --- | --- |
| `OAIAPIKeysApi` | `api_keys()` | `getEnvironmentApiKey` is `get_environment_key` |
| `OAIAuditLogsApi` | `audit_logs()` | `getDetailedAuditLog` is `get` |
| `OAIAuthenticationApi` | `elements()` | `elementsLoginAs` is `login_as` |
| `OAIConditionSetRulesApi` | `condition_set_rules()` | `assignSetPermissions` is `create`, `unassignSetPermissions` is `remove`, `listSetPermissions` is `list` |
| `OAIConditionSetsApi` | `condition_sets()` | |
| `OAIElementsConfigsApi` | `elements_configs()` | |
| `OAIEnvironmentsApi` | `environments()` | `statsEnvironments` is `stats` |
| `OAIPolicyDecisionPointsApi` | `pdps()` | `listPdpConfigs` is `list` |
| `OAIProjectsApi` | `projects()` | |
| `OAIResourceActionsApi` | `resource_actions()` | |
| `OAIResourceAttributesApi` | `resource_attributes()` | |
| `OAIResourceInstancesApi` | `resource_instances()` | |
| `OAIResourceRolesApi` | `resource_roles()` | `assignPermissionsToResourceRole` is `assign_permissions`, `removePermissionsFromResourceRole` is `remove_permissions` |
| `OAIResourcesApi` | `resources()` | `replaceResource` is `replace` |
| `OAIRoleAssignmentsApi` | `role_assignments()` | `assignRole` is `assign`, `unassignRole` is `unassign` |
| `OAIRolesApi` | `roles()` | `assignPermissionsToRole` is `assign_permissions`, `removePermissionsFromRole` is `remove_permissions` |
| `OAITenantsApi` | `tenants()` | `deleteTenantUser` is `remove_user`, `listTenantUsers` is `list_tenant_users` or `all_tenant_users` |
| `OAIUserAttributesApi` | `user_attributes()` | |
| `OAIUsersApi` | `users()` | `replaceUser` is `sync`, `assignRoleToUser` is `assign_role`, `unassignRoleFromUser` is `unassign_role` |

`getApiKeyScope` of `OAIAPIKeysApi` is `client.get_scope()`. Calls that are not here are in
[CPP-1-28](#cpp-1-28--sync-of-a-user-and-parents-of-a-role) and
[CPP-1-29](#cpp-1-29--calls-without-a-replacement).

Before:

```cpp
OpenAPI::OAIUserRoleCreate role;
role.setRole("viewer");
role.setTenant("acme");
users.assignRoleToUser(project, environment, "alice", role);

OpenAPI::OAIAddRolePermissions added;
added.setPermissions({"document:read"});
roles.assignPermissionsToRole(project, environment, "viewer", added);
```

1.0:

```cpp
permit::UserRoleCreate role("viewer");
role.tenant = "acme";
client.users().assign_role("alice", role);

client.roles().assign_permissions("viewer", {"document:read"});
```

These arguments and results are not the same as before:

| Before | 1.0 |
| --- | --- |
| `unassignRoleFromUser` gives an `OAIUserRead` | `users().unassign_role(user, role)` returns nothing. If you need the user, call `users().get`. |
| `assignSetPermissions` gives a list of rules | `condition_set_rules().create(rule)` also returns a list. It can be empty. |
| `elementsLoginAs(input)` with an `OAIUserLoginRequestInput` | `elements().login_as(user, tenant)`. The address for the browser is `ElementsLogin::redirect_url`, a `permit::Secret`. |
| `OAIResourceCreate::setActions` with a `QMap` | The third argument of `permit::ResourceCreate`, a `std::map<std::string, permit::ActionBlockEditable>` |

### CPP-1-28 · Sync of a user, and parents of a role

`replaceUser` is `users().sync`. It takes the key from the `permit::UserCreate`, and also returns
whether the user is new.

A role takes the permissions of other roles through `RoleUpdate::extended_roles`. This list replaces
the stored one, so name every role that the role extends.

Before:

```cpp
users.replaceUser(project, environment, "alice", user);
roles.addParentRole(project, environment, "editor", "viewer");
```

1.0:

```cpp
const permit::UserSyncResult result = client.users().sync(permit::UserCreate("alice"));
std::cout << (result.created ? "created " : "updated ") << result.user.id << '\n';

permit::RoleUpdate changes;
changes.extended_roles = {"viewer"};
client.roles().update("editor", changes);
```

| Before | 1.0 |
| --- | --- |
| `addParentRole`, `removeParentRole` | `RoleUpdate::extended_roles` with `roles().update` |
| `addParentResourceRole`, `removeParentResourceRole` | `ResourceRoleUpdate::extended_roles` with `resource_roles().update` |

If a role on one object must give a role on another one, such as from a folder to its documents, use
`resource_roles().create_role_derivation`.

### CPP-1-29 · Calls without a replacement

1.0 has the calls that an application needs at run time and to manage its policy. These calls have
no method in it:

| Before | What to do |
| --- | --- |
| `OAIAuthenticationApi`: `login`, `devLogin`, `loginElements`, `logoutGet`, `logoutPost`, `me`, `switchOrganization` | These are for the session of a browser. To log a user in to Permit Elements, use `elements().login_as`. |
| `OAIUsersElementsDataApi`: `elementsListUsers`, `elementsCreateUser`, `elementsDeleteUser`, `elementsListRoles`, `elementsAssignRoleToUser`, `elementsUnassignRoleFromUser`, `setConfigActive` | These are for the session of a Permit Element. Use `users()`, `roles()` and `role_assignments()` on your server. |
| `OAIAuditElementsDataApi`: `elementsListAuditLogs` | The same. Use `audit_logs()` on your server. |
| `OAIElementsConfigsApi`: `getElementsConfigRuntime`, `getElementsTypeConfig`, `updateElementsTypePermissions` | Use `elements_configs()`. |
| `OAIDecisionLogsApi`: `listPdpDecisionLogs` | Read `audit_logs()`. |
| `OAIDecisionLogsIngressApi`: `insertOpaDecisionLogs` | None. The PDP sends its logs by itself. |
| `OAIOrganizationsApi`: `createOrganization`, `getOrganization`, `getActiveOrganization`, `listOrganizations`, `updateOrganization`, `deleteOrganization`, `inviteMembersToOrganization`, `listOrganizationInvites`, `cancelInvite` | Use the dashboard. The [documentation][docs] describes the REST API. |
| `OAIMembersApi`: `getAuthenticatedMember`, `getOrganizationMember`, `listOrganizationMembers`, `updateOrganizationMember`, `deleteOrganizationMember` | The same |
| `OAIPolicyGitRepositoriesApi`: `createPolicyRepo`, `getPolicyRepo`, `getActivePolicyRepo`, `listPolicyRepos`, `activatePolicyRepo`, `disableActivePolicyRepo`, `deletePolicyRepo` | The same |
| `OAIPolicyDecisionPointsApi`: `getPdpConfigValues`, `rotatePdpApiKey`, `getAuthenticatingPdpConfigValues`, `getAuthenticatingPdpConfigValuesLegacy` | Use the dashboard. |
| `OAIOPALDataApi`: `getAllData`, `getDataForRole`, `getDataForUser`, `getDataForSetRule` | The PDP uses these calls. To make PDPs read their data again, use `pdps().refresh`. |
| `OAIPolicyApi`: `getOpalDataSources`, `getOpalDataSourcesOpalDataConfigGet` | The same |
| `OAIInstructionsApi`: `listLanguageInstructions` | None |
| `OAIDefaultApi`: `dummy`, `dummyDb`, `getOrganizationV2StressDbOrganizationGet`, `getOrganizationWithAuthn`, `getOrganizationWithAuthz` | None |

Before:

```cpp
OpenAPI::OAIDecisionLogsApi logs;
logs.listPdpDecisionLogs(project, environment, pdp);
```

1.0:

```cpp
permit::AuditLogListOptions options;
options.pdp_id = "the ID of the PDP configuration";
for (const permit::AuditLogRead& log : client.audit_logs().all(options)) {
  std::cout << log.id << '\n';
}
```

## From raw HTTP calls

### CPP-1-30 · Permission checks, and routes with a method

Permission checks are new in 1.0. The generated client is for the Permit API only, so your
application sends its own requests to the PDP. Replace them one by one. The client adds the headers,
finds the project and the environment, and reads the reply. Read also [the changes that the compiler
does not report](#changes-that-the-compiler-does-not-report), because they describe how the client
behaves.

Before:

```cpp
QNetworkRequest request(QUrl("http://localhost:7766/allowed"));
request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
request.setRawHeader("Authorization", "Bearer " + key.toUtf8());
const QJsonObject body{
    {"user", QJsonObject{{"key", "alice"}}},
    {"action", "read"},
    {"resource", QJsonObject{{"type", "document"}, {"key", "readme"}, {"tenant", "acme"}}}};
QNetworkReply *reply = manager.post(request, QJsonDocument(body).toJson());
QObject::connect(reply, &QNetworkReply::finished, &app, [reply] {
    const bool allowed =
        QJsonDocument::fromJson(reply->readAll()).object()["allow"].toBool();
    qInfo() << (allowed ? "allowed" : "denied");
    reply->deleteLater();
});
```

1.0:

```cpp
permit::Resource document("document", "readme");
document.tenant = "acme";

bool allowed = false;
try {
  allowed = client.check("alice", "read", document);
} catch (const permit::Error& error) {
  std::cerr << error.what() << '\n';
}
std::cout << (allowed ? "allowed" : "denied") << '\n';
```

- `client.check("alice", "read", "document:readme")` asks about one object, and `"document"` about
  any object of the type. The first colon splits the type and the key.
- A resource without a tenant is in the tenant `default`. If your application has several tenants,
  set `ClientOptions::default_tenant` to `std::nullopt`. A check without a tenant then throws a
  `std::invalid_argument`, so you find the calls that name none.
- The attributes of a user are in a `permit::User`, and those of a resource in
  `Resource::attributes`. The context is the last argument of `client.check`.
- The PDP is at `http://localhost:7766` unless you name another one. The cloud PDP at
  `https://cloudpdp.api.permit.io` does not evaluate attribute-based rules. For these, run the PDP
  container.

[Permission checks](docs/checks.md) has a sample for each kind of question. The calls to the PDP:

| Route | 1.0 |
| --- | --- |
| `POST /allowed` | `client.check` |
| `POST /allowed/bulk` | `client.bulk_check` or `client.filter_objects` |
| `POST /allowed/all-tenants` | `client.check_in_all_tenants` |
| `POST /allowed_url` | `client.check_url` |
| `POST /user-permissions` | `client.get_user_permissions` |
| `POST /user-tenants` | `client.get_user_tenants` |
| `POST /authorized_users` | `client.get_authorized_users` |
| `GET /local/role_assignments` | `client.get_local_role_assignments` or `client.get_all_local_role_assignments` |
| `/access/v1/*` | `auth_zen()` |
| `/facts/*` | The same methods as for the Permit API, with `ClientOptions::facts_via_pdp` |

For the Permit API, find the longest route in this table that yours starts with. `{p}` is the
project, and `{e}` the environment.

| Route | 1.0 |
| --- | --- |
| `/v2/api-key/scope` | `client.get_scope` |
| `/v2/api-key` | `api_keys()` |
| `/v2/auth/elements_login_as` | `elements()` |
| `/v2/projects` | `projects()` |
| `/v2/projects/{p}/envs` | `environments()` |
| `/v2/policy_guards` | `policy_guards()` |
| `/v2/facts/{p}/{e}/users`, `/v2/facts/{p}/{e}/bulk/users` | `users()` |
| `/v2/facts/{p}/{e}/tenants`, `/v2/facts/{p}/{e}/bulk/tenants` | `tenants()` |
| `/v2/facts/{p}/{e}/role_assignments` | `role_assignments()` |
| `/v2/facts/{p}/{e}/resource_instances`, `/v2/facts/{p}/{e}/bulk/resource_instances` | `resource_instances()` |
| `/v2/facts/{p}/{e}/relationship_tuples` | `relationship_tuples()` |
| `/v2/facts/{p}/{e}/set_rules` | `condition_set_rules()` |
| `/v2/facts/{p}/{e}/user_invites` | `user_invites()` |
| `/v2/facts/{p}/{e}/access_requests` | `access_requests()` |
| `/v2/facts/{p}/{e}/proxy_configs` | `proxy_configs()` |
| `/v2/schema/{p}/{e}/resources` | `resources()` |
| `/v2/schema/{p}/{e}/resources/{resource}/actions` | `resource_actions()` |
| `/v2/schema/{p}/{e}/resources/{resource}/action_groups` | `resource_action_groups()` |
| `/v2/schema/{p}/{e}/resources/{resource}/attributes` | `resource_attributes()` |
| `/v2/schema/{p}/{e}/resources/{resource}/relations` | `resource_relations()` |
| `/v2/schema/{p}/{e}/resources/{resource}/roles` | `resource_roles()` |
| `/v2/schema/{p}/{e}/roles`, `/v2/schema/{p}/{e}/bulk/roles` | `roles()` |
| `/v2/schema/{p}/{e}/groups` | `groups()` |
| `/v2/schema/{p}/{e}/condition_sets` | `condition_sets()` |
| `/v2/schema/{p}/{e}/users/attributes` | `user_attributes()` |
| `/v2/pdps/{p}/{e}/configs` | `pdps()` |
| `/v2/pdps/{p}/{e}/audit_logs` | `audit_logs()` |
| `/v2/elements/{p}/{e}` | `elements_configs()` |
| `/v2/elements/{p}/{e}/config/{config}/access_requests`, `/v2/elements/{p}/{e}/config/{config}/operation_approval` | `elements()` |

In most services, the HTTP method says which call it is:

| Request | 1.0 |
| --- | --- |
| `GET` of a collection, such as `/users` | `list` for one page, and `all` for all of them |
| `POST` to a collection | `create`, and `assign` for a role assignment |
| `GET` of one object, such as `/users/alice` | `get` |
| `PATCH` of one object | `update` |
| `PUT` of one object | `sync` for a user, and `replace` for a resource |
| `DELETE` of one object | `remove`, and `unassign` for a role assignment |

The other methods are in the [API reference][reference].

## Verify the upgrade

Run the tests of the application. Test a user who is allowed, a user who is denied, and a PDP that
can't be reached. The last one must not give access. Search the code and the build files for
`OpenAPI::`, `OAI` and `Permit::client`.

[docs]: https://docs.permit.io/
[old]: https://github.com/permitio/permit-cpp/tree/136e661477341a95e14d18030b702270e24ee79e
[reference]: https://permitio.github.io/permit-cpp/
[skill]: https://github.com/permitio/permit-cpp/blob/main/.agents/skills/permit-cpp-migrate/SKILL.md
