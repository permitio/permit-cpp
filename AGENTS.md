# Working on the Permit.io C++ SDK

The CMake package is `Permit`, its target is `Permit::Permit`, and the namespace is `permit`.
Everything in `permit::detail` and in `src` can change in any version.
[Contributing](CONTRIBUTING.md) has the tools and their versions. Run the checks from the root of
the repository:

```sh
cmake --preset dev
cmake --build --preset dev --parallel 4
build/dev/tests/permit_tests --gtest_filter='UsersServiceTest.*'
ctest --preset dev
python3 -B -m unittest discover -s tests/docs -p '*_test.py'
pnpm test
pnpm exec prek run --all-files
```

- The SDK is C++17 and needs libcurl 7.87.0, and nothing else. No public header includes a header of
  libcurl or of nlohmann/json.
- A failed call always throws. Never turn a failure or an unclear reply into a decision. See
  [Decisions](docs/decisions.md).
- Follow [Add an API operation](docs/adding-operations.md) to add a method. The [spec
  kit](api-specs/README.md) lists the operations. Other SDKs have the same copy, so change a shared
  file in all of them.
- Never edit `include/permit/models`, `src/generated` or `tests/generated`. Change the spec kit, run
  `python3 api-specs/kit.py models`, and commit both together.
- Within a major version, code that uses the SDK keeps compiling and does the same. After an
  intended change of a public header, run `python3 scripts/api_snapshot.py` and commit
  `api/permit-cpp.txt`.
- Test calls against the local stub server: allowed and denied decisions, bad bodies and failed
  requests. Use synthetic users. Never log an API key or a whole reply.
- Do not call a real PDP or the Permit API, and do not post to Slack.
- A tag such as `v1.0.0` starts a release. Never create one, and never start or approve a release
  without the word of a maintainer. See [Publishing](PUBLISHING.md).
- Commit lockfiles with a change of the workflow tools.
- To move an application to version 1.0.0, follow [MIGRATION.md](MIGRATION.md).
