---
name: permit-cpp-migrate
description: Upgrade a C++ application to the Permit SDK 1.0, from the generated Qt client (OpenAPI::OAI*Api) of permitio/permit-cpp or from raw HTTP calls to Permit.
---

# Upgrade a Permit C++ application

Read the [migration guide][guide]. Apply the entries that concern the application, and report the
results with their IDs.

## Every upgrade

1. Find where the build files name the SDK: `CMakeLists.txt`, `*.cmake`, `vcpkg.json`, `*.pro` with
   `client/client.pri`, a submodule or a copy of the sources. Build the application and run its
   tests before you change anything. Do not downgrade.
2. Change the code as described below.
3. Run the tests with fake replies. Never use live Permit credentials or write to a real
   environment.
4. Report each ID that you applied, each place that needs a decision of the owner, and what you did
   not test.

## To 1.0

1. Check that the application builds as C++17 or later, with CMake 3.22 or later, with exceptions,
   and with libcurl 7.87.0 or later.
2. Find every call to Permit: search for `OpenAPI::`, `OAI`, `Permit::client`, `api.permit.io`,
   `cloudpdp`, `7766` and `/allowed`. An application can link the client and still send its own HTTP
   requests.
3. Still on the old code, make sure that a test covers each of these calls: what it sends, the
   result, and what happens if the call fails. Add those that are missing.
4. CPP-1-02, CPP-1-05, CPP-1-06 and CPP-1-08 concern every application. Look at the time limits, at
   the environment variables where the application runs, at the thread of each call, and at who
   catches a failure.
5. Before you change the build file, search for the changes that the compiler does not report:

   | Search for | Entry |
   | --- | --- |
   | `getKey().isEmpty()`, `getId().isEmpty()`, `is_key_Set()`, `isValid()` and `isSet()` on a result, and slots of a `Signal` that test for an empty result | CPP-1-01 |
   | Fake replies in tests that leave fields out, such as `{}` | CPP-1-01 |
   | `setTimeOut(`, the time in a constructor such as `OAIUsersApi(5000)`, and timers and loops that send a call again | CPP-1-02 |
   | `404` and `ContentNotFoundError` after a delete or an unassign, and jobs that try a removal again | CPP-1-02 |
   | `Update` and `Replace` models that get a list, a map or a text that can be empty, and `.isEmpty()` on such a list before the call | CPP-1-03 |
   | `INVALID_VALUE_OPENAPI_GENERATED`, `getValue()`, and `switch` over an `eOAI` enum | CPP-1-04 |
   | `getenv("PERMIT_`, `qgetenv("PERMIT_`, `qEnvironmentVariable("PERMIT_` and these variables in the files that start the application | CPP-1-05 |
   | `QEventLoop`, `exec()`, calls from widgets, QML and slots, and several calls that run at the same time | CPP-1-06 |
   | `setNetworkAccessManager(`, `QNetworkProxy`, `setUseSystemConfiguration`, `http_proxy` and `https_proxy`, and a PDP or an API address that redirects | CPP-1-07 |
   | A call without a `connect` to its `SignalE` or `SignalEFull`, and code around a permission check that goes on after a failure | CPP-1-08 |
   | Keys that come from a request or can be empty, keys with a slash, lists that are a filter, `toLocal8Bit()` and `toLatin1()` | CPP-1-09 |

6. Change the build file with CPP-1-20, and then all calls in the same step:
   - the client: CPP-1-21, CPP-1-22 and CPP-1-23
   - types and models: CPP-1-24 and CPP-1-25
   - calls to the Permit API: CPP-1-26, CPP-1-27 and CPP-1-28. Take the project and the environment
     out of each call when you change its name. They are the first two arguments, but not in
     `listTenantUsers`, `deleteElementsConfig` and `updateElementsConfig`.
   - calls that 1.0 does not have: CPP-1-29. Ask the owner before you remove what they did.
   - permission checks and other requests with an HTTP library: CPP-1-30
7. Put a `catch (const permit::Error&)` around each call, or around the code that makes several.
   Inside of a slot it is always needed. A handler of Qt Concurrent gets the error in a
   `QUnhandledException`, see CPP-1-06. Never allow an action in such a block.
8. Compile with the warnings of the project, and fix what the compiler reports. Do not add a cast or
   an empty `catch` to make it compile.
9. Test a user who is allowed, a user who is denied, and a PDP that cannot be reached. The last one
   must not give access. In the client of the tests, set `options.retry.max_retries = 0`, so that
   they do not wait for repeats. If the application only manages users, roles or other data, test
   each call with a failure instead.
10. Search again for `OpenAPI::`, `OAI` and `Permit::client`. Remove `Qt6::Network` and zlib from
    the build file only if nothing else in the application uses them.

[guide]: https://github.com/permitio/permit-cpp/blob/main/MIGRATION.md
