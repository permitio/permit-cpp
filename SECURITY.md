# Security policy

## Report a vulnerability privately

Use [Report a vulnerability][report] in the **Security** tab of the repository. If the form is
unavailable, write to <support@permit.io>. Keep the details out of public issues and pull requests.

Include the version of the SDK, the operating system, the compiler, the version of libcurl and its
TLS library, the methods that you call, what you expected and what happened, and the shortest code
that shows it. Use synthetic users, resources and tenants. Remove API keys, authorization headers,
whole replies, customer data and private host names from logs.

If a credential was exposed, contact its owner at once, so that it can be revoked and replaced. The
report needs the file, the line and the commit, and never the credential.

## Supported versions and disclosure

| Version | Security fixes |
| --- | --- |
| 1.x | Yes, in a new version |
| The client for Qt from before 1.0.0 | No. The [migration guide](MIGRATION.md) describes the move to 1.x. |

The maintainers answer a report within 7 days. They confirm the impact privately, and release a fix
or publish an advisory within 90 days of the report. They agree on the date of the disclosure with
you. Keep the details private until then.

## Verify a release

Give FetchContent the SHA-256 of the archive with `URL_HASH`, as the [README](README.md) shows.
CMake then refuses any other file. vcpkg does the same with the checksum in our port.

GitHub signs which commit and which files each release has, and nobody can change them afterwards.
The archive also has a signature that names the workflow and the commit that built it. With the
[GitHub CLI](https://cli.github.com) you can check both:

```sh
gh release download v1.0.0 --repo permitio/permit-cpp --pattern '*.tar.gz'
gh release verify-asset v1.0.0 permit-cpp-1.0.0.tar.gz --repo permitio/permit-cpp
gh attestation verify permit-cpp-1.0.0.tar.gz --repo permitio/permit-cpp
```

## Protect the client

- Keep API keys on the server, and use a separate environment of Permit for tests.
- Use `https:` for a PDP or an API that is not on the same machine.
- Take the user and the tenant from the session that your application authenticated.
- A call that fails throws. Deny access if a check throws, and never treat the exception as a
  decision.
- The cloud PDP does not evaluate attribute-based rules, and its reply does not say so. Use the PDP
  container if your policy has such rules.
- libcurl and its TLS library come from your system or from vcpkg. Install their security updates.
  The SDK has a copy of [nlohmann/json](third_party/nlohmann/SOURCE) and uses it only for itself.

[report]: https://github.com/permitio/permit-cpp/security/advisories/new
