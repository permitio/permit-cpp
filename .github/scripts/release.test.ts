import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test, type TestContext } from 'node:test';
import { parse } from 'yaml';

const HERE = 'a'.repeat(40);
const OTHER = 'b'.repeat(40);
const REPOSITORY = 'repos/example/cpp';

/** What the stand-in for `gh` answers: the end of a request, and the JSON for it. */
type Answers = Record<string, unknown>;

/** Answers as GitHub does, and writes down each command. */
const GH = `echo "gh $*" >>"$FOLDER/commands"
case "$1 $2" in
'api '*) answer=$FOLDER/answers/\${2//[^a-z0-9]/_} ;;
'release create') cat >"$FOLDER/notes"; exit ;;
"\${REFUSED-none}") exit 1 ;;
*) exit ;;
esac
for argument; do
  if [[ $argument == */* && $argument != --* ]]; then answer=$FOLDER/answers/\${argument//[^a-z0-9]/_}; fi
done
if [[ ! -e $answer ]]; then
  echo '{"message": "Not Found"}'
  exit 1
fi
if [[ "$*" == *' --jq '* ]]; then jq -r "\${@: -1}" "$answer"; else cat "$answer"; fi`;

function project(context: TestContext, answers: Answers = {}) {
  const folder = mkdtempSync(join(tmpdir(), 'cpp-release-'));
  context.after(() => rmSync(folder, { recursive: true }));
  for (const name of ['answers', 'bin', 'dist', 'include/permit', 'public']) {
    mkdirSync(join(folder, name), { recursive: true });
  }
  const stub = (name: string, body: string) => {
    writeFileSync(join(folder, 'bin', name), `#!/usr/bin/env bash\nset -euo pipefail\n${body}\n`, {
      mode: 0o700,
    });
  };
  stub('gh', GH);
  // Every commit is on main but the other one.
  stub('git', `[[ "$*" == "merge-base --is-ancestor ${HERE} origin/main" ]]`);
  for (const [name, answer] of Object.entries(answers)) {
    const file = `${REPOSITORY}/${name}`.replaceAll(/[^a-z0-9]/gu, '_');
    writeFileSync(join(folder, 'answers', file), JSON.stringify(answer));
  }
  const write = (name: string, text: string) => writeFileSync(join(folder, name), text);
  write('include/permit/version.h', '/// The version.\n#define PERMIT_VERSION "1.2.0"\n');
  write('CHANGELOG.md', '# Changelog\n\n## 1.2.0\n\n- New.\n  More.\n\n## 1.1.0\n\n- Old.\n');
  const read = (name: string) => {
    const file = join(folder, name);
    return existsSync(file) ? readFileSync(file, 'utf8') : '';
  };
  const run = (script: string, env: Record<string, string> = {}) =>
    spawnSync('bash', [join(import.meta.dirname, script)], {
      cwd: folder,
      encoding: 'utf8',
      env: {
        PATH: `${join(folder, 'bin')}:${process.env['PATH']}`,
        FOLDER: folder,
        GITHUB_EVENT_NAME: 'push',
        GITHUB_OUTPUT: join(folder, 'output'),
        GITHUB_REF: 'refs/tags/v1.2.0',
        GITHUB_REPOSITORY: 'example/cpp',
        GITHUB_SHA: HERE,
        TAG: 'v1.2.0',
        ...env,
      },
    });
  return { folder, stub, read, run, write };
}

const checks = (...conclusions: (string | null)[]) => ({
  check_runs: conclusions.map((conclusion) => ({ app: { slug: 'github-actions' }, conclusion })),
});
const ci = `commits/${HERE}/check-runs?check_name=CI&filter=latest`;

test('a commit of main with passed checks can be released or rehearsed', (context) => {
  for (const env of [
    {},
    { GITHUB_EVENT_NAME: 'workflow_dispatch', GITHUB_REF: 'refs/heads/main' },
  ]) {
    const { read, run } = project(context, { [ci]: checks('success') });
    const done = run('check-release.sh', env);
    assert.equal(done.status, 0, done.stdout + done.stderr);
    assert.equal(read('output'), 'version=1.2.0\n');
  }
});

test('every other commit and version is refused, with the reason', (context) => {
  const good: Answers = { [ci]: checks('success') };
  const cases: [string, RegExp, Answers, Record<string, string>][] = [
    ['another version', /has 1\.2\.0/u, good, { GITHUB_REF: 'refs/tags/v1.2.1' }],
    ['a tag without its v', /has 1\.2\.0/u, good, { GITHUB_REF: 'refs/tags/1.2.0' }],
    ['a candidate', /has 1\.2\.0/u, good, { GITHUB_REF: 'refs/tags/v1.2.0-rc.1' }],
    ['a branch', /has 1\.2\.0/u, good, { GITHUB_REF: 'refs/heads/v1.2.0' }],
    ['another event', /pull_request event/u, good, { GITHUB_EVENT_NAME: 'pull_request' }],
    ['a commit outside main', /not on main/u, good, { GITHUB_SHA: OTHER }],
    ['a failed check', /has not passed/u, { [ci]: checks('failure') }, {}],
    ['a running check', /has not passed/u, { [ci]: checks('success', null) }, {}],
    ['no check', /has not passed/u, { [ci]: checks() }, {}],
    [
      'a check of another app',
      /has not passed/u,
      { [ci]: { check_runs: [{ app: { slug: 'other' }, conclusion: 'success' }] } },
      {},
    ],
  ];
  for (const [name, reason, answers, env] of cases) {
    const { read, run } = project(context, answers);
    const refused = run('check-release.sh', env);
    assert.equal(refused.status, 1, name);
    assert.match(refused.stdout, reason, name);
    assert.equal(read('output'), '', name);
  }
});

test('a header without a version, or a version without notes, is refused', (context) => {
  const { run, write } = project(context, { [ci]: checks('success') });
  for (const text of ['## 1.1.0\n\n- Old.\n', '## 1.2.0\n\n## 1.1.0\n\n- Old.\n', '## 1.2.0\n']) {
    write('CHANGELOG.md', text);
    const refused = run('check-release.sh');
    assert.equal(refused.status, 1);
    assert.match(refused.stderr, /needs notes under the heading '## 1\.2\.0'/u);
  }
  for (const version of ['1.2', '01.2.0', '1.2.0-rc.1', '']) {
    write('include/permit/version.h', `#define PERMIT_VERSION "${version}"\n`);
    assert.match(run('check-release.sh').stdout, /needs a version such as/u, version);
  }
});

const environment = {
  name: 'release',
  can_admins_bypass: false,
  deployment_branch_policy: { protected_branches: false, custom_branch_policies: true },
  protection_rules: [{ type: 'required_reviewers', reviewers: [{ type: 'Team' }] }],
};

test('a release needs a protected environment', (context) => {
  const run = (answers: Answers) => project(context, answers).run('check-environment.sh');
  assert.equal(run({ 'environments/release': environment }).status, 0);
  assert.match(run({}).stdout, /administrator has to create it/u);
  for (const own of [
    { can_admins_bypass: true },
    { deployment_branch_policy: null },
    { protection_rules: [] },
    { protection_rules: [{ type: 'required_reviewers', reviewers: [] }] },
    { protection_rules: [{ type: 'wait_timer', wait_timer: 5 }] },
  ]) {
    const refused = run({ 'environments/release': { ...environment, ...own } });
    assert.equal(refused.status, 1, JSON.stringify(own));
    assert.match(refused.stdout, /needs required reviewers/u);
  }
});

const RELEASES = 'releases?per_page=100';
const COMMIT = 'commits/tags/v1.2.0';
const ARCHIVE = 'permit-cpp-1.2.0.tar.gz';

/** A project with the files of a build in dist/. */
function built(context: TestContext, releases: object[], sha = HERE) {
  const made = project(context, { [RELEASES]: releases, [COMMIT]: { sha } });
  made.write(`dist/${ARCHIVE}`, 'archive');
  const { stdout } = spawnSync('cmake', ['-E', 'sha256sum', ARCHIVE], {
    cwd: join(made.folder, 'dist'),
    encoding: 'utf8',
  });
  made.write('dist/SHA256SUMS', stdout);
  const writes = () =>
    made
      .read('commands')
      .split('\n')
      .filter((line) => line.startsWith('gh release'));
  return { ...made, writes };
}

const CREATE =
  `gh release create v1.2.0 dist/${ARCHIVE} dist/SHA256SUMS --repo example/cpp ` +
  '--draft --verify-tag --title 1.2.0 --notes-file -';
const PUBLISH = 'gh release edit v1.2.0 --repo example/cpp --draft=false --latest';

test('a release is a draft until it has all its files', (context) => {
  const { read, run, writes } = built(context, [{ tag_name: 'v1.1.0', draft: false }]);
  const done = run('publish-release.sh');
  assert.equal(done.status, 0, done.stdout + done.stderr);
  assert.deepEqual(writes(), [CREATE, PUBLISH]);
  assert.equal(read('notes'), '- New.\n  More.\n');
});

test('a second run replaces a draft, and leaves a published release alone', (context) => {
  const halfway = built(context, [{ tag_name: 'v1.2.0', draft: true }]);
  assert.equal(halfway.run('publish-release.sh').status, 0);
  const remove = 'gh release delete v1.2.0 --repo example/cpp --yes';
  assert.deepEqual(halfway.writes(), [remove, CREATE, PUBLISH]);

  const published = built(context, [{ tag_name: 'v1.2.0', draft: false }]);
  const done = published.run('publish-release.sh');
  assert.equal(done.status, 0);
  assert.match(done.stdout, /published already/u);
  assert.deepEqual(published.writes(), []);
});

test('nothing is published from another commit, with changed files or without an answer', (context) => {
  const moved = built(context, [], OTHER);
  assert.match(moved.run('publish-release.sh').stdout, /is at b{40} now/u);
  const changed = built(context, []);
  changed.write(`dist/${ARCHIVE}`, 'another archive');
  const silent = project(context, { [COMMIT]: { sha: HERE } });
  silent.write('dist/SHA256SUMS', changed.read('dist/SHA256SUMS'));
  silent.write(`dist/${ARCHIVE}`, 'archive');
  for (const { read, run } of [moved, changed, silent]) {
    assert.notEqual(run('publish-release.sh').status, 0);
    assert.doesNotMatch(read('commands'), /gh release/u);
  }
});

test('the published files are the tested ones, and both signatures count', (context) => {
  const verify = (env: Record<string, string> = {}, published = 'archive') => {
    const { folder, read, run, stub, write } = built(context, []);
    write(`public/${ARCHIVE}`, published);
    write('public/SHA256SUMS', read('dist/SHA256SUMS'));
    stub(
      'curl',
      `while (($# > 1)); do
  if [[ $1 == --output ]]; then target=$2; fi
  shift
done
echo "curl $1" >>"$FOLDER/commands"
cp "$FOLDER/public/\${1##*/}" "$target"`,
    );
    stub('python3', 'echo "python3 $*" >>"$FOLDER/commands"');
    const { status, stdout } = run('verify-release.sh', env);
    const downloaded = /\S+(?=\/permit-cpp-1\.2\.0\.tar\.gz)/gu;
    assert.ok(existsSync(folder));
    return { status, stdout, commands: read('commands').replaceAll(downloaded, 'FOLDER') };
  };
  const good = verify();
  assert.equal(good.status, 0, good.stdout);
  assert.deepEqual(good.commands.trimEnd().split('\n'), [
    `curl FOLDER/${ARCHIVE}`,
    'curl https://github.com/example/cpp/releases/download/v1.2.0/SHA256SUMS',
    'gh release verify v1.2.0 --repo example/cpp',
    `gh release verify-asset v1.2.0 FOLDER/${ARCHIVE} --repo example/cpp`,
    `gh attestation verify FOLDER/${ARCHIVE} --repo example/cpp --signer-workflow ` +
      'example/cpp/.github/workflows/publish.yml --source-ref refs/tags/v1.2.0',
    `python3 -B scripts/consumer.py fetch FOLDER/${ARCHIVE} --url FOLDER/${ARCHIVE}`,
  ]);
  assert.match(verify({}, 'another').stdout, /not the one that this run tested/u);
  assert.match(verify({ REFUSED: 'release verify' }).stdout, /Are immutable releases on/u);
  for (const step of ['release verify', 'release verify-asset', 'attestation verify']) {
    const refused = verify({ REFUSED: step });
    assert.notEqual(refused.status, 0, step);
    assert.doesNotMatch(refused.commands, /python3/u, step);
  }
});

interface Job {
  needs?: string | string[];
  if?: string;
  environment?: { name: string };
  steps?: { uses?: string; run?: string; with?: Record<string, unknown> }[];
}

const { on, jobs } = parse(readFileSync('.github/workflows/publish.yml', 'utf8')) as {
  on: Record<string, unknown>;
  jobs: Record<string, Job>;
};

test('only a tag starts a release, and a manual run is always a rehearsal', () => {
  assert.deepEqual(on, { push: { tags: ['v*'] }, workflow_dispatch: null });
  assert.equal(jobs['publish']?.if, "github.event_name == 'push'");

  /** The jobs that `name` waits for, directly or not. */
  const before = (name: string): string[] =>
    [jobs[name]?.needs ?? []].flat().flatMap((need) => [need, ...before(need)]);
  const rehearsed = ['validate', 'build', 'consume'];
  assert.deepEqual([...new Set(before('publish'))].toSorted(), rehearsed.toSorted());
  for (const name of ['verify', 'reference']) {
    // Without always() or a like function, a job is skipped with the one that it needs.
    assert.ok(before(name).includes('publish'), name);
    assert.equal(jobs[name]?.if, undefined, name);
  }
  assert.match(jobs['notify']?.if ?? '', /github\.event_name == 'push'/u);
  assert.match(jobs['notify-rehearsal']?.if ?? '', /github\.event_name == 'workflow_dispatch'/u);
  assert.deepEqual(jobs['notify-rehearsal']?.needs, rehearsed);
  const known = [...rehearsed, 'publish', 'verify', 'reference', 'notify', 'notify-rehearsal'];
  assert.deepEqual(Object.keys(jobs).toSorted(), known.toSorted());
});

test('the approved job checks the approval first, and publishes what the others tested', () => {
  for (const [name, { environment: protectedBy, steps = [] }] of Object.entries(jobs)) {
    assert.equal(protectedBy?.name, name === 'publish' ? 'release' : undefined, name);
    const downloads = steps.filter(({ uses }) => uses?.includes('/download-artifact@'));
    for (const { with: inputs } of downloads) {
      assert.equal(inputs?.['artifact-ids'], '${{ needs.build.outputs.artifact }}', name);
    }
    assert.equal(downloads.length, ['consume', 'publish', 'verify'].includes(name) ? 1 : 0, name);
    // A cache could bring in a file that another workflow wrote.
    assert.ok(!steps.some(({ uses }) => uses?.includes('/cache')), name);
  }
  const steps = jobs['publish']?.steps ?? [];
  const runs = steps.map(({ uses, run }) => uses?.replace(/@.*/u, '') ?? run);
  assert.deepEqual(runs, [
    'actions/checkout',
    'bash .github/scripts/check-environment.sh',
    'actions/download-artifact',
    'actions/attest',
    'bash .github/scripts/publish-release.sh',
  ]);
});

/** Returns the version of this checkout. */
function current() {
  const header = readFileSync('include/permit/version.h', 'utf8');
  const version = /PERMIT_VERSION "(.*)"/u.exec(header)?.[1];
  assert.ok(version);
  return version;
}

test('the commands that verify a release name the version of this checkout', () => {
  const named = readFileSync('SECURITY.md', 'utf8').matchAll(/(?:v|permit-cpp-)(\d+\.\d+\.\d+)/gu);
  assert.deepEqual([...new Set([...named].map(([, version]) => version))], [current()]);
});

test('the changelog of this checkout has notes that also work on the page of the release', () => {
  const { status, stdout } = spawnSync(
    'bash',
    [join(import.meta.dirname, 'release-notes.sh'), current()],
    { encoding: 'utf8' },
  );
  assert.equal(status, 0);
  // A link has to be whole there, because the page knows no other file and no list of links.
  for (const [link, target = ''] of stdout.matchAll(/\]([([][^)\]]*)/gu)) {
    assert.match(target, /^\(https:\/\//u, link);
  }
});
