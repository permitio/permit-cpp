# Working on the Permit.io C++ API client

Use C++17, Qt 6.4+, zlib and CMake 3.24+. See [Contributing](CONTRIBUTING.md) for setup,
pinned tooling, hooks and the generated source review process.

## Required checks

Run from the repository root after installing the workflow tools.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure --no-tests=error
bash .github/scripts/check-client.sh
pnpm exec prek run --all-files
pnpm test
```

## Repository conventions

- Preserve `OpenAPI` types, Qt method and signal signatures, and the CMake targets
  `client` and `Permit::client`. Review the installed example in [README.md](README.md)
  when changing consumers' build settings.
- Treat `client/OAI*.h` and `client/OAI*.cpp` as generated code. Review the actual
  diff and tests before updating `.openapi-generator/client.sha256`.
- Keep C++ tests in `tests/`. Use local fixtures, synthetic users and fake keys.
  Never log request headers, response bodies or credentials.
- Keep automation under `.github/scripts` and its private package at the repository
  root. Audit the lockfile before installing and disable lifecycle scripts. Test Slack
  messages with `dry-run: true` of the shared action, without a post.
- Follow [SECURITY.md](SECURITY.md) for private disclosures. This repository has no
  package publishing job.
