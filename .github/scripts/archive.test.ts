import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { cpSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { test, type TestContext } from 'node:test';

const PORT = 'permitio-permit-cpp';

/** A small repository with the scripts of this one. */
function repository(context: TestContext) {
  const folder = mkdtempSync(join(tmpdir(), 'cpp-archive-'));
  context.after(() => rmSync(folder, { recursive: true }));
  const env: NodeJS.ProcessEnv = {
    ...process.env,
    GIT_CONFIG_GLOBAL: '/dev/null',
    PATH: `${join(folder, 'bin')}:${process.env['PATH']}`,
  };
  const run = (command: string, ...args: string[]) =>
    spawnSync(command, args, { cwd: folder, encoding: 'utf8', env });
  const write = (name: string, text: string, mode = 0o600) => {
    mkdirSync(dirname(join(folder, name)), { recursive: true });
    writeFileSync(join(folder, name), text, { mode });
  };
  const read = (name: string) => readFileSync(join(folder, name), 'utf8');
  const git = (...args: string[]) => {
    const own = ['-c', 'user.name=Example', '-c', 'user.email=example@example.com'];
    const done = run('git', ...own, ...args);
    assert.equal(done.status, 0, done.stderr);
    return done.stdout.trim();
  };
  const commit = () => {
    git('add', '--all', '--', '.', ':!bin', ':!dist');
    git('commit', '--quiet', '--message', 'Change');
  };
  for (const name of ['scripts', 'ports']) {
    cpSync(name, join(folder, name), { recursive: true });
  }
  // The registry of this repository has the versions that are released already.
  write('versions/baseline.json', '{"default": {}}\n');
  git('init', '--quiet');
  return { commit, git, read, run, write };
}

function sdk(context: TestContext) {
  const made = repository(context);
  for (const name of readFileSync('scripts/archive-files.txt', 'utf8').trimEnd().split('\n')) {
    made.write(name, `${name}\n`);
  }
  made.write('include/permit/version.h', '#define PERMIT_VERSION "1.2.0"\n');
  made.write('src/core/url.cpp', 'int url;\n');
  made.write('src/CMakeLists.txt', 'add_library(permit)\n');
  made.write('tests/url_test.cpp', 'int test;\n');
  made.commit();
  const build = () => made.run('bash', 'scripts/build_archive.sh');
  return { ...made, build };
}

test('the archive has the sources of the last commit, and the same bytes each time', (context) => {
  const { build, read, run, write } = sdk(context);
  const done = build();
  assert.equal(done.status, 0, done.stderr);
  const sums = read('dist/SHA256SUMS');
  assert.match(sums, /^[0-9a-f]{64} {2}permit-cpp-1\.2\.0\.tar\.gz\n$/u);
  const listed = run('tar', '-tzf', 'dist/permit-cpp-1.2.0.tar.gz').stdout.split('\n');
  assert.ok(listed.every((name) => name === '' || name.startsWith('permit-cpp-1.2.0/')));
  assert.ok(listed.includes('permit-cpp-1.2.0/src/core/url.cpp'));
  assert.ok(!listed.some((name) => name.includes('test')));

  // What is not in a commit does not count.
  write('src/core/url.cpp', 'int other;\n');
  assert.equal(build().status, 0);
  assert.equal(read('dist/SHA256SUMS'), sums);
});

test('the checksum has the same line end on Windows', (context) => {
  const { build, read, write } = sdk(context);
  const sum = 'a'.repeat(64);
  write('bin/cmake', `#!/usr/bin/env bash\nprintf '${sum}  %s\\r\\n' "\${@: -1}"\n`, 0o700);
  const done = build();
  assert.equal(done.status, 0, done.stderr);
  assert.equal(read('dist/SHA256SUMS'), `${sum}  permit-cpp-1.2.0.tar.gz\n`);
});

test('a file that nobody listed, a missing one and a wrong version stop the build', (context) => {
  for (const [name, text, reason] of [
    ['src/core/notes.md', 'text\n', /has other files/u],
    ['cmake/Extra.cmake', 'text\n', /has other files/u],
    ['scripts/archive-files.txt', 'CMakeLists.txt\nMISSING\n', /has other files/u],
    ['include/permit/version.h', '#define PERMIT_VERSION "1.2"\n', /needs a line such as/u],
  ] as const) {
    const { build, commit, write } = sdk(context);
    write(name, text);
    commit();
    const refused = build();
    assert.equal(refused.status, 1, name);
    assert.match(refused.stderr, reason, name);
  }
});

test('a released version gets into the port and into the registry once', (context) => {
  const { commit, git, read, run, write } = repository(context);
  commit();
  write(
    'bin/curl',
    '#!/usr/bin/env bash\nset -euo pipefail\necho "${@: -1}" >"${@: -2:1}"\n',
    0o700,
  );
  write('bin/gh', '#!/usr/bin/env bash\nexit "${GH_EXIT-0}"\n', 0o700);
  const update = (version: string) => run('bash', 'scripts/update_port.sh', version);
  const versions = () =>
    (JSON.parse(read(`versions/p-/${PORT}.json`)) as { versions: Record<string, unknown>[] })
      .versions;
  for (const [index, version] of ['1.0.0', '1.1.0'].entries()) {
    const done = update(version);
    assert.equal(done.status, 0, done.stderr);
    assert.match(read(`ports/${PORT}/portfile.cmake`), /^ {4}SHA512 [0-9a-f]{128}$/mu);
    const { version: own } = JSON.parse(read(`ports/${PORT}/vcpkg.json`)) as { version: string };
    assert.equal(own, version);
    const staged = git('diff', '--cached', '--name-only').split('\n');
    commit();
    assert.equal(git('status', '--porcelain', '--', 'ports', 'versions'), '');
    assert.ok(staged.includes('versions/baseline.json'));
    // vcpkg takes the port from this tree of the commit.
    const tree = git('rev-parse', `HEAD:ports/${PORT}`);
    assert.deepEqual(versions()[0], { 'git-tree': tree, version, 'port-version': 0 });
    assert.equal(versions().length, index + 1);
    assert.deepEqual(JSON.parse(read('versions/baseline.json')), {
      default: { [PORT]: { baseline: version, 'port-version': 0 } },
    });
  }
  assert.match(update('1.0.0').stderr, /has 1\.0\.0 already/u);
  for (const wrong of ['', 'v1.2.0', '1.2']) assert.match(update(wrong).stderr, /without a v/u);
  write('bin/gh', '#!/usr/bin/env bash\nexit 1\n', 0o700);
  assert.notEqual(update('1.2.0').status, 0);
  assert.equal(git('status', '--porcelain', '--', 'ports', 'versions'), '');
});
