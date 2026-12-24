# Contributing to the Permit.io C++ API client

The library wraps the management API using Qt's event loop. Build from source
with CMake 3.24+, a C++17 compiler, zlib and Qt 6.4+ (Core, Gui, Network and Test).
CI builds with GCC and Clang on Ubuntu 24.04.

## Build and test locally

Run these commands from the repository root. Install Ninja for the CI build below
or omit `-G Ninja` to use the default CMake generator.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_COMPILE_WARNING_AS_ERROR=ON -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --no-tests=error
cmake --install build --prefix "$PWD/build/install"
```

Use a new build directory if you change generators or move from Qt 5 to Qt 6.
The previous Qt 5 and C++14 build settings no longer apply. For applications that
already build the `client` directory as a CMake subdirectory, the `client` target
remains available. Consumers of the installed package should link `Permit::client`
as shown in the [README](README.md#read-a-user). CI builds the two fenced
example files against the installed package and checks the missing-credentials exit code.

Add regression cases in [tests](tests/). Use synthetic models and local network
fixtures. Cover error signals and timeouts when changing request handling. Keep
tests independent of live Permit environments and credentials.

## Review generated files

[OpenAPI Generator](.openapi-generator/VERSION) produced the original client.
The source schema and a complete generation recipe are absent from this snapshot.
The inventory and SHA-256 check detect changes to generated files. They cannot
prove that a new schema produces the same output.

```sh
bash .github/scripts/check-client.sh
```

This check requires `sha256sum` from GNU coreutils. Before accepting changes to
`client/OAI*.cpp` or `client/OAI*.h`, inspect the diff for API compatibility,
authentication, request encoding and error handling. Update the inventory in
`.openapi-generator/FILES` if file names changed and keep CMake sources in sync.
After reviewing and testing the change, run the following and commit the updated
`.openapi-generator/client.sha256` with the source.

```sh
bash .github/scripts/check-client.sh --write
bash .github/scripts/check-client.sh
```

## Install hooks and check workflows

Use the Node.js and pnpm versions pinned in [package.json](package.json).
The private package at the repository root tracks workflow tools so Dependabot
can check them. The workflow tests also need Bash, `jq` and `yq` v4. These tools are only required
for maintaining the repository. Applications do not need Node.js to use the C++ library.

```sh
pnpm audit --audit-level=low
pnpm install --frozen-lockfile --ignore-scripts
pnpm exec prek install
pnpm exec prek run --all-files
pnpm test
```

Hooks check C++ test formatting, spelling, script linting, types, lockfile consistency,
workflow security and secrets. Run `clang-format -i tests/client_tests.cpp` to
apply the repository's style to the client tests. Review the diff before committing.

The weekly [security workflow](.github/workflows/security.yml) audits the workflow
lockfile, scans Git history for secrets and reports the Dependabot queue. Qt and
its dependencies come from your system. Apply vendor security updates separately.

The workflows post to Slack with the shared action `slack-notify` of
[permitio/actions](https://github.com/permitio/actions). The `config` of the step says what
the message reports. With `dry-run: true` the action posts nothing and has the message in
its output `payload`. Do not print the message of the security scan in a public log.

## Pull requests and distribution

Open pull requests against `main`. Describe the behavior change, compatibility impact,
test results and any changes to the generated client. Follow the
[code of conduct](CODE_OF_CONDUCT.md) and [security policy](SECURITY.md).

This repository distributes source. A merge into `main` does not publish packages
or create a release. Consumers can pin a reviewed commit and install it locally using
the CMake commands above.
