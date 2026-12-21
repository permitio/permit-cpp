# Permit.io C++ API client

Use this Qt 6 library to manage users, tenants, roles and other resources through
the Permit.io management API. It wraps REST operations in asynchronous C++ methods
and Qt signals. For authorization decisions, use a [Policy Decision Point][pdp].

## Build, test and install

Use CMake 3.24+, a C++17 compiler, zlib and Qt 6.4+ (Core, Network, Gui and Test).
On Ubuntu 24.04, install `cmake`, `build-essential`, `zlib1g-dev`, `libxkbcommon-dev`
and `qt6-base-dev`.
The macOS SDK includes zlib. If CMake cannot find Qt, add its installation prefix
to `CMAKE_PREFIX_PATH`.

From the repository root, build the library, run local tests and install to a private prefix.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --no-tests=error
cmake --install build --prefix "$PWD/build/install"
```

The tests need no Permit credentials. Use `-DBUILD_TESTING=OFF` at configuration
time for a library-only build without Qt Test.

## Read a user

Create a `build/example` directory. Save the two files below there to try a lookup
from a trusted server. This makes one GET request to Permit and leaves user data unchanged.

### CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.24)
project(PermitExample LANGUAGES CXX)
find_package(Permit CONFIG REQUIRED)
add_executable(read-user main.cpp)
target_link_libraries(read-user PRIVATE Permit::client)
```

### main.cpp

```cpp
#include <OAIUsersApi.h>

#include <QCoreApplication>
#include <QDebug>
#include <QNetworkReply>
#include <QUrl>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    const auto key = qEnvironmentVariable("PERMIT_API_KEY");
    const auto project = qEnvironmentVariable("PERMIT_PROJECT_ID");
    const auto environment = qEnvironmentVariable("PERMIT_ENVIRONMENT_ID");
    const auto user = qEnvironmentVariable("PERMIT_USER_ID");
    if (key.isEmpty() || project.isEmpty() || environment.isEmpty() || user.isEmpty()) {
        qCritical() << "Set the Permit API key, project, environment and user IDs.";
        return 2;
    }

    OpenAPI::OAIUsersApi users;
    users.setNewServerForAllOperations(QUrl(QStringLiteral("https://api.permit.io")));
    users.setBearerToken(key);
    users.setTimeOut(5000);
    QObject::connect(&users, &OpenAPI::OAIUsersApi::getUserSignal, &app,
                     [](const OpenAPI::OAIUserRead &record) {
                         if (record.getKey().isEmpty()) {
                             qWarning() << "Missing user key in the response.";
                             QCoreApplication::exit(1);
                             return;
                         }
                         qInfo() << "User retrieved.";
                         QCoreApplication::quit();
                     });
    QObject::connect(
        &users, &OpenAPI::OAIUsersApi::getUserSignalE, &app,
        [](const OpenAPI::OAIUserRead &, QNetworkReply::NetworkError error, const QString &) {
            qWarning() << "User lookup failed." << static_cast<int>(error);
            QCoreApplication::exit(1);
        });
    users.getUser(project, environment, user);
    return app.exec();
}
```

### Build and run the example

Run these commands from the repository root.

```sh
cmake -S build/example -B build/example-out -DPermit_DIR="$PWD/build/install/lib/cmake/Permit"
cmake --build build/example-out
```

Set the project, environment and existing user IDs in `PERMIT_PROJECT_ID`,
`PERMIT_ENVIRONMENT_ID` and `PERMIT_USER_ID`. Supply a key with permission to read
that user as `PERMIT_API_KEY` through a server-side secret store. Keep keys out of
distributed desktop applications, source files and logs.

```sh
./build/example-out/read-user
```

A successful lookup prints `User retrieved.` and exits with code 0. Exit code 1 indicates
a failed request or missing user key. Exit code 2 indicates missing configuration.

## Working with the API

Keep the API object alive while the Qt event loop handles the request. Register both
signals before calling the method. Error strings can include the response body, so
avoid logging them. The timeout is in milliseconds.

Set the base URL explicitly. The generated client appends `/v2/...` to the host.
Use `setNewServerForAllOperations` for the entire API object or `setNewServer`
for a single operation. Only send bearer tokens to a trusted HTTPS endpoint.
Use the final API host directly because the client rejects redirects.

Browse the headers for the exact methods and signal signatures in this source snapshot.

- [Users](client/OAIUsersApi.h) and [tenants](client/OAITenantsApi.h)
- [Roles](client/OAIRolesApi.h) and [role assignments](client/OAIRoleAssignmentsApi.h)
- [Projects](client/OAIProjectsApi.h) and [environments](client/OAIEnvironmentsApi.h)
- [Resources](client/OAIResourcesApi.h) and [instances](client/OAIResourceInstancesApi.h)

See the [Permit API reference][api] for endpoint details. This repository distributes
source. Newer REST operations may be absent from the generated headers.

[Contributing](CONTRIBUTING.md) · [Report a vulnerability](SECURITY.md) ·
[Code of conduct](CODE_OF_CONDUCT.md) · [Apache 2.0 license](LICENSE) · [Notices](NOTICE)

[api]: https://api.permit.io/v2/redoc
[pdp]: https://docs.permit.io/concepts/pdp
