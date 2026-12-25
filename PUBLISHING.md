# Publishing the C++ SDK

A release is a tag such as `v1.1.0`, and a GitHub release with the archive
`permit-cpp-1.1.0.tar.gz`. Applications get this archive with FetchContent or with vcpkg. A new tag
starts the [release workflow](.github/workflows/publish.yml), which publishes only after a person
approved it. A push to a branch, a merge and a pull request publish nothing.

GitHub never accepts the tag of a published release twice, and nobody can replace its files. So the
fix of a bad version is a new version, and a [rehearsal](#rehearse-a-release) comes before each
release.

## Prepare a release

1. Set the number in `include/permit/version.h`, such as `1.1.0`. CMake and the release read it
   there. Run `python3 scripts/api_snapshot.py`, because the snapshot of the public API has it too.
   There are no release candidates.
2. Write the notes in the [changelog](CHANGELOG.md) under a heading with this number, such as
   `## 1.1.0`. Use whole addresses for links, because the page of the release shows the same text.
3. Set the number in the commands of the [security policy](SECURITY.md#verify-a-release).
4. Merge to `main` and wait until `CI` is green.
5. [Rehearse](#rehearse-a-release) this commit, and then release it.

## Rehearse a release

```sh
gh workflow run publish.yml --repo permitio/permit-cpp --ref main
```

This does everything that a release does before the approval, with the number in
`include/permit/version.h`. It checks the changelog, `CI` and the environment `release`. Then it
builds the archive twice and compares the two, and compares its files with the reviewed list in
`scripts/archive-files.txt`. It installs the archive on Linux, macOS and Windows with FetchContent,
with `find_package` and with the vcpkg port, and runs the first example of the README each time on a
stand-in for the PDP. It posts the result to Slack. It creates nothing and needs no approval.

A rehearsal cannot try what needs the approval: the signature and the release. It also cannot read
whether immutable releases are on. A release finds that out only after it is public, so look at
step 4 of the [setup](#maintainer-setup) first.

The same check of the archive runs on your machine, with Python 3.12 and CMake. It takes the archive
of your last commit, and skips vcpkg if `VCPKG_ROOT` is not set:

```sh
bash scripts/rehearse.sh
```

## Release

An administrator creates the tag, because a rule keeps version tags for administrators. The tag is
the number with a `v`. Use the commit that was rehearsed:

```sh
git tag v1.1.0 <full SHA of the commit>
git push origin v1.1.0
```

Then open the run of the workflow, look at the results of the first three jobs, choose **Review
deployments** and approve the environment `release`.

| Job | What it does |
| --- | --- |
| `validate` | Checks that the tag, the code and the changelog have the same version, that the commit is on `main` with a green `CI`, and that a release needs an approval |
| `build` | Builds the archive and its checksum |
| `consume` | Installs the archive in three ways on Linux, macOS and Windows |
| Approval | A person allows the release |
| `publish` | Signs the archive, and publishes the release with the archive, `SHA256SUMS` and the notes |
| `verify` | Downloads the public files, compares them with the tested ones, checks both signatures, and uses the archive with its public address |
| `reference` | Publishes the [API reference][reference] |
| `notify` | Posts the result to Slack |

`publish` is the only job that can change the repository. It runs no code from the internet, and
takes the archive that the jobs before it tested.

## After the release

The vcpkg port and the README have the checksum of the archive, which is known only now. Open a pull
request with both:

```sh
git switch --create port-1.1.0 origin/main
bash scripts/update_port.sh 1.1.0
git commit --message "Update the vcpkg port to 1.1.0"
```

`scripts/update_port.sh` downloads the archive, checks that it is the one of the release, and writes
the port in `ports/` and the list of versions in `versions/`. Then set the version and the SHA-256
from `SHA256SUMS` in the installation part of the [README](README.md). `CI` of the pull request
installs the new version from this repository, which is a [registry][registry] of vcpkg.

Merge the pull request with **Squash and merge**. An entry in `versions/` never changes after that.

## If a release fails

Use **Re-run failed jobs** in the same run. GitHub allows it for 30 days. A second run of `publish`
asks for the approval again, and changes nothing if the release is public already.

| What failed | What to do |
| --- | --- |
| `validate` | The log says what is wrong. If `CI` was not green yet or a setting is wrong, repair that and run the failed jobs again. If the commit is wrong, delete the tag, and start again with a good one. |
| `build` or `consume` | If the cause is not in the commit, such as a lost connection, run the failed jobs again. Otherwise delete the tag, repair the code, and start again. |
| `publish` | Look at the [releases][releases] first. If the version is not public, run the failed jobs again. |
| `verify`, because GitHub did not sign the release | Immutable releases are off. Turn them on for the next version. This version stays as it is. |
| `verify`, for another reason | Do not announce the version. Find the reason, and release a new version. |
| `reference` | The version is out and good. Run the failed jobs again. |

An administrator can delete a tag only as long as it has no published release.

To withdraw a bad version, release a fixed one first. Then name the problem in the notes of the bad
one, here and on GitHub, and publish a [security advisory][advisories] if it is a vulnerability.

## The API reference

<https://permitio.github.io/permit-cpp/> shows the headers of the newest release. The [reference
workflow](.github/workflows/reference.yml) builds it from the tag that GitHub marks as "Latest". To
publish it again:

```sh
gh workflow run reference.yml --repo permitio/permit-cpp --ref main
```

`bash scripts/reference.sh` builds the same pages in `build/reference`, with Doxygen 1.18.0. It
fails if Doxygen warns, for example about a public name without a text. `CI` runs it too.

## Maintainer setup

An administrator does these steps once, in this order.

1. **Allowed actions.** The repository runs only selected actions. The list needs those in
   [.github/workflows](.github/workflows/) that are not from GitHub: `permitio/actions/*`,
   `pnpm/action-setup` and `zizmorcore/zizmor-action`.
2. **Environment `release`.** In **Settings**, **Environments**, create `release`:
   - Required reviewers: the team of the maintainers. Leave **Prevent self-review** off, because the
     team is small. Whoever created the tag may then approve the release.
   - Turn **Allow administrators to bypass** off.
   - Deployment branches and tags: **Selected branches and tags**, with the tag pattern `v*` and no
     branch.
3. **Tag rule.** Create a ruleset for the tags `v*` that lets only administrators create, move or
   delete one.
4. **Immutable releases.** Turn them on in the general settings of the repository. They count for
   later releases only.
5. **Pages.** In **Settings**, **Pages**, choose **GitHub Actions** as the source. The environment
   `github-pages` needs the branch `main` and the tag pattern `v*`, because a release runs on its
   tag.
6. **About.** Describe the SDK in the text and the topics of the repository.
7. **Rehearse.**

The workflows read the secrets `PERMITIO_RND_SLACK_WEBHOOK_URL` and
`PERMITIO_SECURITY_ALERTS_SLACK_WEBHOOK_URL`, which the organization shares with this repository.

The rule for `main` requires the check `CI`, the last job of the [CI
workflow](.github/workflows/tests.yml), which waits for the others. A new job needs no change of the
rule.

[advisories]: https://github.com/permitio/permit-cpp/security/advisories
[reference]: https://permitio.github.io/permit-cpp/
[registry]: https://learn.microsoft.com/vcpkg/maintainers/registries
[releases]: https://github.com/permitio/permit-cpp/releases
