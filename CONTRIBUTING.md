# Contributing to the Permit.io C++ SDK

Open a pull request against `main`. Describe the change, what it means for an application that uses
the SDK, and how you tested it. Add a test for each fix. Follow the [code of
conduct](CODE_OF_CONDUCT.md), and report vulnerabilities [privately](SECURITY.md).

## Set up a checkout

You need:

- CMake 3.22 or later, and a compiler for C++17: GCC 11, Clang 14, Xcode 16.4, Visual Studio 2022 or
  later
- libcurl 7.87.0 or later with its headers, and the command `openssl` for the TLS tests
- The locale `de_DE.UTF-8`, which one test uses
- Python 3.11 or later for the [spec kit](api-specs/README.md) and the tests that use it
- Git and Bash
- Node.js and pnpm in the versions of [package.json](package.json), and `jq`, only for the workflow
  scripts in [.github/scripts](.github/scripts/) and for the Git hooks

Run these commands from the root of the repository:

```sh
cmake --preset dev
pnpm install --frozen-lockfile --ignore-scripts
pnpm exec prek install
```

## Check a change

```sh
cmake --build --preset dev --parallel 4
ctest --preset dev
clang-tidy --quiet -p build/dev src/services/users.cpp
pnpm exec prek run --all-files
```

The preset `dev` builds with the address and undefined-behaviour sanitizers. `tsan` has the thread
sanitizer. The tests need no API key and no network, because a server on your machine answers them.
Only the first run of CMake downloads GoogleTest. Never print an API key or a whole reply, and use
synthetic users in tests.

| Folder | Contents |
| --- | --- |
| `include/permit` | The public headers. Everything in `permit::detail` can change in any version. |
| `src` | The code of the SDK |
| `include/permit/models`, `src/generated`, `tests/generated` | Written by `python3 api-specs/kit.py models` from the spec. Do not edit them. |
| `api-specs` | The pinned API specs, the list of operations, and the wire cases that other SDKs have too |
| `tests/conformance` | Plays the wire cases against the SDK |
| `tests/consumer` | The project of a customer, which builds with the installed SDK |
| `fuzz` | Fuzz targets with their inputs. They need the Clang of LLVM. |
| `examples` | One small program for each service |
| `docs` | Guides, and the settings of the documentation site |
| `third_party` | Copies of other projects with their checksums |
| `ports`, `versions` | The vcpkg registry. Only `scripts/update_port.sh` changes them, after a release. |

- To add a method for an operation of the API, follow [Add an API
  operation](docs/adding-operations.md).
- A change of the public headers changes `api/permit-cpp.txt`. Run `python3 scripts/api_snapshot.py`
  after an intended one, and review the difference. Within a major version, code that uses the SDK
  keeps compiling, and does the same.
- A new file in the root of the repository stays out of the archive of a release. If applications
  need it, change `scripts/build_archive.sh` and `scripts/archive-files.txt` together. `bash
  scripts/rehearse.sh` builds the archive from your last commit and uses it as a customer does.
- `bash scripts/reference.sh` builds the documentation site in `build/reference`, with Doxygen
  1.18.0: the README, the guides, the migration guide, the changelog and the API reference. It fails
  for a public name without a text and for a link that leads nowhere. Add a new guide to
  `docs/reference.dox` and to the README.
- `tests/docs/samples_test.py` compiles and runs each C++ sample of the README, the guides and the
  comments of the headers. A new sample needs a case in `sample_cases.py` beside it.

A pull request builds the SDK once on each system. `main` builds every row of
[build-rows.json](.github/build-rows.json): each supported system and compiler, the oldest and the
newest libcurl, and C++17, C++20 and C++23. The first job that fails stops the others. The tests
have to cover 95% of the lines that are not generated.

## Dependencies

The SDK needs only libcurl at run time. A weekly scan checks the lockfile of the workflow tools and
the Git history.

Dependabot opens pull requests for npm, GitHub Actions, the Git hooks, the Python tools in
[.github/python](.github/python/) and the libcurl of vcpkg in [.github/vcpkg](.github/vcpkg/). It
does not know these versions, so update them by hand, with the checksum or the digest beside each:

- the systems, compilers, containers and versions of libcurl in
  [build-rows.json](.github/build-rows.json), and the checksums of libcurl in
  [install-libcurl.sh](.github/scripts/install-libcurl.sh)
- Clang 23 in [install-linux.sh](.github/scripts/install-linux.sh). Its packages change with each
  fix, so only the key is pinned.
- GoogleTest in [tests/CMakeLists.txt](tests/CMakeLists.txt)
- nlohmann/json in [SOURCE](third_party/nlohmann/SOURCE)
- Doxygen in [install-doxygen.sh](.github/scripts/install-doxygen.sh)
- Gitleaks in [install-gitleaks.sh](.github/scripts/install-gitleaks.sh), and zizmor in the
  workflows

After a change of `.github/python/requirements.in`, write the lockfile beside it with the command in
its first lines.

## Workflows

The rule for `main` requires the check `CI` alone, which waits for every other job of its workflow.
Each Monday, `security.yml` scans the dependencies and the history, and `spec-drift.yml` compares
the published API specs with the pinned ones.

The workflows post to Slack with the shared action `slack-notify` of
[permitio/actions](https://github.com/permitio/actions). The `config` of the step says what the
message reports. With `dry-run: true` the action posts nothing and has the message in its output
`payload`. Do not print the message of the security scan in a public log.

A merge into `main` publishes nothing. See [Publishing](PUBLISHING.md) for the maintainers' steps.
