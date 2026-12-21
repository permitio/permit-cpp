import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test, type TestContext } from 'node:test';
import { parse } from 'yaml';
import { WEBHOOK } from '#ci/slack-testing.ts';

interface Job {
  name: string;
  if?: string;
  'timeout-minutes': number;
  steps: { run?: string }[];
}

interface Workflow {
  on: { pull_request: null; push: { branches: string[] } };
  permissions: { contents: string };
  jobs: Record<string, Job> & {
    ci: Job & { needs: string[] };
    alert: Job;
  };
}

const workflow = parse(readFileSync('.github/workflows/tests.yml', 'utf8')) as Workflow;
const { jobs } = workflow;

test('CI protects every PR and requires every relevant job', () => {
  assert.deepEqual(workflow.on, { pull_request: null, push: { branches: ['main'] } });
  assert.deepEqual(workflow.permissions, { contents: 'read' });
  for (const job of Object.values(jobs)) {
    assert.ok(job['timeout-minutes'] > 0);
  }
  assert.equal(jobs.ci.name, 'CI');
  assert.equal(jobs.ci.if, 'always()');
  const gates = Object.keys(jobs).filter((name) => name !== 'ci' && name !== 'alert');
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
        env: { GITHUB_EVENT_NAME: event, RESULTS: JSON.stringify({ ...results, ...overrides }) },
      }).status;
    assert.equal(run({}), 0);
    for (const name of jobs.ci.needs) {
      for (const result of ['failure', 'cancelled', 'skipped']) {
        if (results[name]?.result !== result) {
          assert.equal(run({ [name]: { result } }), 1);
        }
      }
    }
  }
});

function tempDirectory(context: TestContext) {
  const folder = mkdtempSync(join(tmpdir(), 'cpp-ci-'));
  context.after(() => rmSync(folder, { recursive: true }));
  return folder;
}

test('a failed gate on main links the run, and a refused Slack post fails', (context) => {
  const alert = jobs.alert.steps[0]?.run;
  assert.ok(alert);
  const folder = tempDirectory(context);
  writeFileSync(join(folder, 'curl'), '#!/usr/bin/env bash\nset -euo pipefail\ncat\nexit 22\n', {
    mode: 0o700,
  });
  const run = (webhook: string) =>
    spawnSync('bash', ['-euo', 'pipefail', '-c', alert], {
      encoding: 'utf8',
      env: {
        PATH: `${folder}:${process.env['PATH']}`,
        WEBHOOK: webhook,
        GITHUB_SERVER_URL: 'https://github.com',
        GITHUB_REPOSITORY: 'example/sdk',
        GITHUB_RUN_ID: '123',
      },
    });
  const missing = run('');
  assert.equal(missing.status, 0);
  assert.match(missing.stdout, /notice/u);
  assert.equal(run('https://example.invalid').status, 1);
  const refused = run(WEBHOOK);
  assert.equal(refused.status, 22);
  assert.match(refused.stdout, /example\/sdk\/actions\/runs\/123/u);
});

test('an unverified Gitleaks download is rejected before extraction', (context) => {
  const folder = tempDirectory(context);
  writeFileSync(
    join(folder, 'curl'),
    '#!/usr/bin/env bash\nset -euo pipefail\necho invalid > "$RUNNER_TEMP/gitleaks.tar.gz"\n',
    { mode: 0o700 },
  );
  const result = spawnSync('bash', ['.github/scripts/install-gitleaks.sh'], {
    encoding: 'utf8',
    env: { RUNNER_TEMP: folder, PATH: `${folder}:${process.env['PATH']}`, LC_ALL: 'C' },
  });
  assert.equal(result.status, 2);
  assert.match(result.stderr, /Gitleaks checksum mismatch/u);
});

test('Gitleaks rejects empty scans, failed git commands and findings', (context) => {
  const folder = tempDirectory(context);
  const scan = (message: string, code: number) => {
    writeFileSync(
      join(folder, 'gitleaks'),
      `#!/usr/bin/env bash\nset -euo pipefail\necho "${message}"\nexit ${code}\n`,
      { mode: 0o700 },
    );
    return spawnSync('bash', ['.github/scripts/scan-commits.sh'], {
      env: {
        PATH: `${folder}:${process.env['PATH']}`,
        RUNNER_TEMP: folder,
        SCAN_BASE: 'a'.repeat(40),
        SCAN_HEAD: 'b'.repeat(40),
      },
    }).status;
  };
  writeFileSync(
    join(folder, 'git'),
    `#!/usr/bin/env bash
set -euo pipefail
case "$1" in
rev-parse) echo false ;;
rev-list) echo 1 ;;
cat-file) exit 0 ;;
*) exit 2 ;;
esac
`,
    { mode: 0o700 },
  );
  assert.equal(scan('1 commits scanned.', 0), 0);
  assert.equal(scan('0 commits scanned.', 0), 2);
  assert.equal(scan('1 commits scanned. stderr is not empty', 0), 2);
  assert.equal(scan('1 commits scanned.', 10), 1);
  assert.equal(scan('1 commits scanned.', 127), 2);
});

test('the reviewed snapshot must match generated filenames and contents', (context) => {
  const folder = tempDirectory(context);
  const run = (...args: string[]) =>
    spawnSync('bash', [join(import.meta.dirname, 'check-client.sh'), ...args], { cwd: folder })
      .status;
  mkdirSync(join(folder, 'client'));
  mkdirSync(join(folder, '.openapi-generator'));
  const manifest = join(folder, '.openapi-generator', 'FILES');
  const header = join(folder, 'client', 'OAIExample.h');
  assert.equal(run(), 1);
  writeFileSync(manifest, 'client/OAIExample.h\n');
  writeFileSync(header, 'class Example {};\n');
  assert.equal(run(), 1);
  assert.equal(run('--write'), 0);
  assert.equal(run(), 0);
  writeFileSync(header, 'class Changed {};\n');
  assert.equal(run(), 1);
  writeFileSync(manifest, 'client/OAIExample.h\nclient/OAIOther.cpp\n');
  assert.equal(run('--write'), 1);
});

test('CTest reports cannot be empty, malformed, failed or skipped', (context) => {
  const file = join(tempDirectory(context), 'report.xml');
  const run = (report: string) => {
    writeFileSync(file, report);
    return spawnSync('bash', ['.github/scripts/check-tests.sh', file]).status;
  };
  const valid = `<testsuite tests="1" failures="0" skipped="0" disabled="0">
    <testcase name="client" status="run">
      <system-out>Totals: 3 passed, 0 failed, 0 skipped, 0 blacklisted, 4ms</system-out>
    </testcase>
  </testsuite>`;
  assert.equal(run(valid), 0);
  for (const report of [
    '',
    '<testsuite',
    valid.replace('3 passed', '2 passed'),
    valid.replace('0 skipped', '1 skipped'),
    valid.replace('0 blacklisted', '1 blacklisted'),
    valid.replace('tests="1"', 'tests="0"'),
    valid.replace('tests="1"', 'tests="2"'),
    valid.replace('status="run"', 'status="notrun"'),
    valid.replace('failures="0"', 'failures="1"'),
    valid.replace('skipped="0"', 'skipped="1"'),
    valid.replace('disabled="0"', 'disabled="1"'),
  ]) {
    assert.equal(run(report), 1);
  }
});

test('Node reports must contain test cases and reject skips in nested suites', (context) => {
  const file = join(tempDirectory(context), 'node.xml');
  const run = (cases: string) => {
    writeFileSync(file, `<testsuites><testsuite>${cases}</testsuite></testsuites>`);
    return spawnSync('bash', ['.github/scripts/check-tests.sh', file]).status;
  };
  assert.equal(run(''), 1);
  const good = '<testcase name="worked"/>';
  assert.equal(run(good), 0);
  for (const tag of ['skipped', 'error', 'failure']) {
    assert.equal(run(`${good}<testcase name="bad"><${tag}/></testcase>`), 1);
  }
});

test('install checks reject a missing or empty library, header or CMake config', (context) => {
  const folder = tempDirectory(context);
  const prefix = join(folder, 'install');
  writeFileSync(join(folder, 'cmake'), '#!/usr/bin/env bash\nset -euo pipefail\nexit 0\n', {
    mode: 0o700,
  });
  const run = () =>
    spawnSync('bash', ['.github/scripts/build.sh'], {
      env: { RUNNER_TEMP: folder, PATH: `${folder}:${process.env['PATH']}` },
    }).status;
  mkdirSync(join(prefix, 'include'), { recursive: true });
  mkdirSync(join(prefix, 'lib', 'cmake', 'Permit'), { recursive: true });
  for (const component of [
    'lib/libclient.a',
    'include/OAIHttpRequest.h',
    'lib/cmake/Permit/PermitConfig.cmake',
  ]) {
    const file = join(prefix, component);
    assert.equal(run(), 1);
    writeFileSync(file, '');
    assert.equal(run(), 1);
    writeFileSync(file, 'content');
  }
  assert.equal(run(), 0);
});

test('check the documented consumer without network credentials', (context) => {
  const folder = tempDirectory(context);
  const readme = join(folder, 'README.md');
  const executable = join(folder, 'build/example-out/read-user');
  mkdirSync(join(folder, 'build/example-out'), { recursive: true });
  writeFileSync(join(folder, 'cmake'), '#!/usr/bin/env bash\nset -euo pipefail\nexit 0\n', {
    mode: 0o700,
  });
  const run = () =>
    spawnSync('bash', [join(import.meta.dirname, 'check-example.sh')], {
      cwd: folder,
      env: {
        RUNNER_TEMP: folder,
        PATH: `${folder}:${process.env['PATH']}`,
        PERMIT_API_KEY: 'offline',
        PERMIT_USER_ID: 'offline',
        PERMIT_PROJECT_ID: 'offline',
        PERMIT_ENVIRONMENT_ID: 'offline',
      },
    }).status;
  writeFileSync(readme, '');
  assert.equal(run(), 1);
  writeFileSync(readme, '```cpp\nint main() {}\n```\n```cmake\nproject(Example)\n```\n');
  writeFileSync(executable, '#!/usr/bin/env bash\nset -euo pipefail\nexit 0\n', { mode: 0o700 });
  assert.equal(run(), 1);
  writeFileSync(
    executable,
    `#!/usr/bin/env bash
set -euo pipefail
if env | grep -q '^PERMIT_'; then exit 1; fi
exit 2
`,
  );
  assert.equal(run(), 0);
});
