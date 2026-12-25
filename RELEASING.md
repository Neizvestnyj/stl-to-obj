# Releasing stl2obj

## Prepare the final change

Keep notes under `Unreleased` until the last change for the version is ready.
Include the following updates in the same commit as that change. Mention the
version in the pull request description so reviewers know that merging it
will start the release once CI passes.

1. Bump the patch version for compatible fixes or release workflow changes,
   the minor version for backward-compatible features, or the major version
   for breaking changes.
2. Set the version in `pyproject.toml` and run `uv lock`. Check the diff
   in `uv.lock` for unrelated changes.
3. In [CHANGELOG.md](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CHANGELOG.md),
   move the notes under `Unreleased` to `## [X.Y.Z] - YYYY-MM-DD`. Use the
   date of the last included change. Update both comparison links.

## After the merge

When CI passes on `master`, GitHub Actions tags the tested commit as
`vX.Y.Z`, checks the source distribution and tests the installed wheels.
It uploads the package to PyPI via Trusted Publishing. Only then does it
publish the GitHub Release with the changelog notes and comparison link.

For a dry run, start [Release distributions](https://github.com/Neizvestnyj/stl-to-obj/actions/workflows/release.yml)
with both publishing options off. To test an upload, select only TestPyPI.
Manual production runs require the matching tag and a successful CI run on
`master` for that commit.

## If a release stalls

Check the workflow history and PyPI before retrying.

- **The tag exists but no release run started.** Rerun
  [Prepare production release](https://github.com/Neizvestnyj/stl-to-obj/actions/workflows/release-tag.yml)
  for the tested commit.
- **PyPI has the new version but the GitHub Release failed.** Rerun only
  the failed GitHub Release job.
