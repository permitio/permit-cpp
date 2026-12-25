# Changelog

Every version has a tag, such as `v1.0.0`, and a [GitHub release][releases] with the archive of the
SDK. The text of a version is also the text of its release.

## 1.0.0

The first release of the Permit.io SDK for C++. Its public API is new. The [migration
guide](https://github.com/permitio/permit-cpp/blob/main/MIGRATION.md) describes the way from the
client for Qt that was in this repository before, and from your own HTTP calls.

- The SDK needs C++17, CMake 3.22 and libcurl 7.87.0 or later, and it does not need Qt. Get it with
  FetchContent, with vcpkg or from its sources, and link `Permit::Permit`.
- `permit::Client` is the client. It reads the API key and the addresses from `PERMIT_API_KEY`,
  `PERMIT_PDP_URL` and `PERMIT_API_URL` if you do not set them. Threads can share one client.
  `with_scope` and `with_timeout` return other clients on the same connections.
- The client has the decisions: `check`, `bulk_check`, `filter_objects`, `check_in_all_tenants`,
  `check_url`, `get_user_tenants`, `get_user_permissions` and `get_authorized_users`.
  `get_local_role_assignments` and `get_all_local_role_assignments` list the role assignments that
  the PDP holds. `auth_zen()` has the evaluations, searches and metadata of AuthZEN. See
  [Decisions](https://github.com/permitio/permit-cpp/blob/main/docs/decisions.md).
- 27 more services manage users, tenants, roles, resources, relationships, condition sets, projects,
  environments and the other parts of the Permit API. Each one has an
  [example](https://github.com/permitio/permit-cpp/tree/main/examples).
- A list comes as one `Page`, and `all()` reads the pages as a loop needs them. Models are structs
  with typed members. An update tells null from a value that you leave out.
- Every call that fails throws a `permit::Error`, also when a reply is not what the SDK expects.
  Common statuses have a class of their own, such as `NotFoundError`. A value that cannot be sent
  throws `std::invalid_argument`.
- Each call has one time limit for all its attempts, 30 seconds by default. The SDK sends a request
  again only where this cannot do the same thing twice. See [the HTTP
  client](https://github.com/permitio/permit-cpp/blob/main/docs/http-client.md).
- `facts_via_pdp` sends users, tenants, role assignments and other facts through the PDP container,
  and `wait_for_sync` asks it to wait until a change reaches it.
- No exception, log line or output of `<<` shows an API key. `<<` also hides the email, the name and
  the attributes of a user. An exception has the answer of the API, which can name a user.
- Each release has a tag, an archive and a signature that nobody can change. [Verify a
  release](https://github.com/permitio/permit-cpp/blob/main/SECURITY.md#verify-a-release) says how
  to check them.

[releases]: https://github.com/permitio/permit-cpp/releases
