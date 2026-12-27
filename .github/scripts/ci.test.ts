import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { test, type TestContext } from 'node:test';
import { parse } from 'yaml';

interface Step {
  uses?: string;
  run?: string;
  with?: Record<string, unknown>;
}

interface Job {
  name?: string;
  uses?: string;
  if?: string;
  needs?: string | string[];
  permissions?: Record<string, string>;
  strategy?: { 'fail-fast'?: boolean };
  'runs-on'?: string;
  'timeout-minutes'?: number;
  steps?: Step[];
}

interface Workflow {
  on: Record<string, unknown>;
  permissions: Record<string, string>;
  jobs: Record<string, Job>;
}

interface Ci extends Workflow {
  jobs: Record<string, Job> & {
    ci: Job & { needs: string[]; steps: Step[] };
    alert: Job;
  };
}

interface Row {
  name: string;
  runner: string;
  container?: string;
  compiler?: string;
  generator?: string;
  standard: number;
  libcurl: string;
  triplet?: string;
  'pull-request'?: boolean;
}

const FOLDER = '.github/workflows';

function read(file: string) {
  return parse(readFileSync(join(FOLDER, file), 'utf8')) as Workflow;
}

const ci = read('tests.yml') as Ci;
const { jobs } = ci;
const workflows = readdirSync(FOLDER).map((file) => ({ file, ...read(file) }));
const rows = JSON.parse(readFileSync('.github/build-rows.json', 'utf8')) as Row[];

function scratch(context: TestContext) {
  const folder = mkdtempSync(join(tmpdir(), 'cpp-ci-'));
  context.after(() => rmSync(folder, { recursive: true }));
  return folder;
}

function program(folder: string, name: string, text: string) {
  writeFileSync(join(folder, name), `#!/usr/bin/env bash\nset -euo pipefail\n${text}\n`, {
    mode: 0o700,
  });
}

test('CI protects every PR and requires every relevant job', () => {
  assert.deepEqual(ci.on, { pull_request: null, push: { branches: ['main'] } });
  assert.deepEqual(ci.permissions, { contents: 'read' });
  assert.equal(jobs.ci.name, 'CI');
  assert.equal(jobs.ci.if, 'always()');
  assert.equal(jobs.alert.needs, 'ci');
  const gates = Object.keys(jobs).filter((name) => !/^(?:ci|alert|stop-after-.*)$/u.test(name));
  assert.deepEqual(jobs.ci.needs.toSorted(), gates.toSorted());
});

test('a cancelled, failed or unexpectedly skipped check blocks CI', () => {
  const gate = jobs.ci.steps[0]?.run;
  assert.ok(gate);
  for (const event of ['pull_request', 'push']) {
    const results = Object.fromEntries(
      jobs.ci.needs.map((name) => [
        name,
        { result: name === 'review' && event === 'push' ? 'skipped' : 'success' },
      ]),
    );
    const run = (overrides: Record<string, { result: string }>): number | null =>
      spawnSync('bash', ['-euo', 'pipefail', '-c', gate], {
        env: {
          PATH: process.env['PATH'],
          GITHUB_EVENT_NAME: event,
          RESULTS: JSON.stringify({ ...results, ...overrides }),
        },
      }).status;
    assert.equal(run({}), 0);
    for (const name of jobs.ci.needs) {
      for (const result of ['failure', 'cancelled', 'skipped']) {
        if (results[name]?.result !== result) {
          assert.equal(run({ [name]: { result } }), 1, `${name} ${result} on ${event}`);
        }
      }
    }
  }
});

test('the first failure of a job stops the whole run', () => {
  const stops = Object.entries(jobs).filter(([name]) => name.startsWith('stop-after-'));
  const watched = stops.flatMap(([name, { needs = [], if: condition, permissions, steps }]) => {
    // It runs only after a failure, so that it never cancels a good run.
    assert.equal(condition, 'failure() && github.event.pull_request.head.repo.fork != true', name);
    assert.deepEqual(permissions, { actions: 'write' }, name);
    // Nothing else runs next to this permission.
    assert.equal(steps?.length, 1, name);
    assert.match(steps[0]?.run ?? '', /^gh run cancel "\$GITHUB_RUN_ID" [^\n]*$/u, name);
    if (typeof needs === 'string') assert.equal(name, `stop-after-${needs}`);
    return needs;
  });
  // A failure of `rows` counts for `build`, which needs it.
  assert.equal(jobs['build']?.needs, 'rows');
  assert.deepEqual(['rows', ...watched].toSorted(), jobs.ci.needs.toSorted());
  for (const [name, { strategy }] of Object.entries(jobs)) {
    assert.equal(strategy?.['fail-fast'], undefined, name);
  }
});

test.skip('a pull request builds one row for each system, and main builds all of them', (context) => {
  const folder = scratch(context);
  const choose = (event: string) => {
    const output = join(folder, event);
    const { status } = spawnSync('bash', ['.github/scripts/build-rows.sh'], {
      env: { PATH: process.env['PATH'], GITHUB_EVENT_NAME: event, GITHUB_OUTPUT: output },
    });
    assert.equal(status, 0);
    const [, chosen = ''] = readFileSync(output, 'utf8').split(/^rows=/u);
    return JSON.parse(chosen) as Row[];
  };
  const all = choose('push').map(({ name }) => name);
  assert.deepEqual(
    all,
    rows.map(({ name }) => name),
  );
  const few = choose('pull_request');
  assert.ok(few.length < rows.length);
  assert.ok(few.every((row) => !('pull-request' in row)));
  const systems = few.map(({ runner, container }) => container?.split(':')[0] ?? runner);
  assert.deepEqual(systems, [
    'ubuntu-22.04',
    'ubuntu-24.04',
    'ubuntu-26.04',
    'alpine',
    'macos-15',
    'windows-2022',
  ]);
});

test('every row is complete, and has a name of its own', () => {
  assert.equal(new Set(rows.map(({ name }) => name)).size, rows.length);
  assert.deepEqual([...new Set(rows.map(({ standard }) => standard))].toSorted(), [17, 20, 23]);
  for (const { name, runner, container, compiler, generator, libcurl, triplet } of rows) {
    assert.equal(generator === undefined, !runner.startsWith('windows-'), name);
    assert.equal(compiler === undefined, runner.startsWith('windows-'), name);
    assert.equal(triplet === undefined, libcurl !== 'vcpkg', name);
    assert.match(libcurl, /^(?:system|vcpkg|\d+\.\d+\.\d+)$/u, name);
    assert.match(container ?? '@sha256:', /@sha256:(?:[a-f0-9]{64})?$/u, name);
  }
});

test('libcurl from vcpkg changes the path only on Windows', (context) => {
  const script = resolve('.github/scripts/install-vcpkg.sh');
  for (const system of ['linux', 'windows']) {
    const folder = scratch(context);
    const [added, variables] = [join(folder, 'added'), join(folder, 'variables')];
    program(folder, 'vcpkg', ':');
    if (system === 'windows') program(folder, 'cygpath', `printf '%s\\n' "$2"`);
    const { status } = spawnSync('bash', [script], {
      cwd: folder,
      env: {
        PATH: `${folder}:${process.env['PATH']}`,
        GITHUB_ENV: variables,
        GITHUB_PATH: added,
        TRIPLET: 'a-triplet',
        VCPKG_INSTALLATION_ROOT: folder,
      },
    });
    assert.equal(status, 0, system);
    assert.match(readFileSync(variables, 'utf8'), /^CMAKE_PREFIX_PATH=\/.*\/a-triplet\n$/u, system);
    assert.equal(existsSync(added), system === 'windows', system);
  }
});

/** Returns the oldest version of a library that CMake takes, with three numbers. */
function oldest(library: string) {
  const asked = new RegExp(`find_package\\(${library} (\\d+\\.\\d+)(\\.\\d+)? `, 'u').exec(
    readFileSync('CMakeLists.txt', 'utf8'),
  );
  assert.ok(asked, library);
  return `${asked[1]}${asked[2] ?? '.0'}`;
}

test('the oldest libcurl of the rows is the one that CMake asks for', () => {
  const built = rows.map(({ libcurl }) => libcurl).filter((version) => /^\d/u.test(version));
  assert.equal(built.toSorted()[0], oldest('CURL'));
});

test('the vcpkg port asks for the versions that CMake asks for', () => {
  // Without them, vcpkg takes those of the baseline of a customer, which can be too old.
  const { dependencies } = JSON.parse(
    readFileSync('ports/permitio-permit-cpp/vcpkg.json', 'utf8'),
  ) as { dependencies: { name: string; host?: boolean; 'version>='?: string }[] };
  assert.deepEqual(
    dependencies.filter(({ host }) => host !== true),
    [
      { name: 'curl', 'version>=': oldest('CURL') },
      { name: 'nlohmann-json', 'version>=': oldest('nlohmann_json') },
    ],
  );
});

test('every action is pinned, and no checkout keeps its token', () => {
  for (const { file, jobs: all } of workflows) {
    for (const [name, job] of Object.entries(all)) {
      const where = `${file} ${name}`;
      if (job.uses !== undefined) {
        assert.match(job.uses, /^\.\/\.github\/workflows\//u, where);
        continue;
      }
      assert.ok((job['timeout-minutes'] ?? 0) > 0, where);
      for (const { uses = '', with: inputs } of job.steps ?? []) {
        assert.match(uses, /^$|@[a-f0-9]{40}$/u, where);
        if (uses.startsWith('actions/checkout@')) {
          assert.equal(inputs?.['persist-credentials'], false, where);
        }
      }
    }
  }
});

test('a job that installs from the vcpkg registry has the whole history', () => {
  // vcpkg takes a listed version from its own commit, and a later one can have changed the port.
  const jobsWithRegistry = workflows.flatMap(({ file, jobs: all }) =>
    Object.entries(all)
      .filter(([, { steps = [] }]) => steps.some(({ run }) => run?.includes('scripts/rehearse.sh')))
      .map(([name, { steps = [] }]) => {
        const checkout = steps.find(({ uses }) => uses?.startsWith('actions/checkout@'));
        return [`${file} ${name}`, checkout?.with?.['fetch-depth']];
      }),
  );
  assert.deepEqual(jobsWithRegistry, [
    ['publish.yml consume', 0],
    ['tests.yml package', 0],
  ]);
});

test('only these jobs can write', () => {
  const writes = workflows.flatMap(({ file, permissions, jobs: all }) => {
    assert.ok(!Object.values(permissions).includes('write'), file);
    return Object.entries(all).flatMap(([name, job]) =>
      Object.entries(job.permissions ?? {})
        .filter(([, access]) => access === 'write')
        .map(([permission]) => `${file} ${name} ${permission}`),
    );
  });
  assert.deepEqual(writes.toSorted(), [
    'publish.yml publish attestations',
    'publish.yml publish contents',
    'publish.yml publish id-token',
    'publish.yml reference id-token',
    'publish.yml reference pages',
    'reference.yml deploy id-token',
    'reference.yml deploy pages',
    'security.yml gitleaks security-events',
    'tests.yml review pull-requests',
    'tests.yml stop-after-build actions',
    'tests.yml stop-after-checks actions',
    'tests.yml stop-after-coverage actions',
    'tests.yml stop-after-fuzz actions',
    'tests.yml stop-after-lint actions',
    'tests.yml stop-after-package actions',
    'tests.yml stop-after-sanitize actions',
  ]);
});

test('every script that a workflow runs is there', () => {
  for (const { file, jobs: all } of workflows) {
    const runs = Object.values(all).flatMap(({ steps = [] }) => steps.map(({ run = '' }) => run));
    const scripts = runs
      .join('\n')
      .matchAll(/(?:^|\s)((?:\.github|api-specs|scripts)\/[\w/.-]+\.(?:sh|ts|py|txt))\b/gu);
    for (const [, script = ''] of scripts) assert.ok(existsSync(script), `${file}: ${script}`);
  }
});

test('a script that changes the path or a variable ends its step', () => {
  for (const { file, jobs: all } of workflows) {
    for (const { run = '' } of Object.values(all).flatMap(({ steps = [] }) => steps)) {
      // GitHub gives the change to the steps after this one, and not to the next line.
      for (const line of run.trimEnd().split('\n').slice(0, -1)) {
        const [script = ''] = /\.github\/scripts\/[\w-]+\.sh/u.exec(line) ?? [];
        const text = script === '' ? '' : readFileSync(script, 'utf8');
        assert.doesNotMatch(text, /GITHUB_(?:ENV|PATH)/u, `${file}: ${line}`);
      }
    }
  }
});

test('Dependabot updates every list of dependencies', () => {
  const config = parse(readFileSync('.github/dependabot.yml', 'utf8')) as {
    updates: { 'package-ecosystem': string; directory: string; cooldown: object }[];
  };
  const updates = config.updates.map((entry) => [entry['package-ecosystem'], entry.directory]);
  assert.deepEqual(updates, [
    ['npm', '/'],
    ['github-actions', '/'],
    ['pre-commit', '/'],
    ['uv', '/.github/python'],
    ['vcpkg', '/.github/vcpkg'],
  ]);
  for (const { cooldown } of config.updates) assert.ok('default-days' in cooldown);
});

test('an unverified Gitleaks download is rejected before extraction', (context) => {
  const folder = scratch(context);
  program(folder, 'curl', 'echo invalid > "$RUNNER_TEMP/gitleaks.tar.gz"');
  const result = spawnSync('bash', ['.github/scripts/install-gitleaks.sh'], {
    encoding: 'utf8',
    env: { RUNNER_TEMP: folder, PATH: `${folder}:${process.env['PATH']}`, LC_ALL: 'C' },
  });
  assert.equal(result.status, 2);
  assert.match(result.stderr, /Gitleaks checksum mismatch/u);
});

test('Gitleaks rejects empty scans, failed git commands and findings', (context) => {
  const folder = scratch(context);
  const scan = (message: string, code: number) => {
    program(folder, 'gitleaks', `echo "${message}"\nexit ${code}`);
    return spawnSync('bash', ['.github/scripts/scan-commits.sh'], {
      env: {
        PATH: `${folder}:${process.env['PATH']}`,
        RUNNER_TEMP: folder,
        SCAN_BASE: 'a'.repeat(40),
        SCAN_HEAD: 'b'.repeat(40),
      },
    }).status;
  };
  program(
    folder,
    'git',
    `case "$1" in
rev-parse) echo false ;;
rev-list) echo 1 ;;
cat-file) exit 0 ;;
*) exit 2 ;;
esac`,
  );
  assert.equal(scan('1 commits scanned.', 0), 0);
  assert.equal(scan('0 commits scanned.', 0), 2);
  assert.equal(scan('1 commits scanned. stderr is not empty', 0), 2);
  assert.equal(scan('1 commits scanned.', 10), 1);
  assert.equal(scan('1 commits scanned.', 127), 2);
});
