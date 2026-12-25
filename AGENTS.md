# stl2obj contributor instructions

## Git workflow

- Start task branches from `master`. Use `feature/` for new functionality,
  `enhancement/` for improvements, `refactor/` for internal restructuring,
  `bugfix/` for fixes, and `hotfix/` for urgent fixes.
- Use a short lowercase kebab-case description. Prefix it with the GitHub issue
  number when there is one, for example `bugfix/42-fix-negative-obj-indices`.
- Leave commits to the maintainer. Propose English Conventional Commit headers
  of at most 72 characters, for example `ci: publish GitHub releases after PyPI`.
- Keep local plans and design notes in `docs/superpowers/` out of commits.
  Do not stage them or include them in pull requests.
- The maintainer reviews and accepts each branch. Wait for explicit acceptance
  before starting the next branch, and verify its dependencies are on `master`.
- Write all pull request titles and descriptions in English. Keep test results
  and skipped-test counts out of pull request descriptions.
- Switch branches in a checkout used by another subagent only with explicit
  approval from the user or the subagent orchestrator.
- Leave changes staged by the user in the index unless the user explicitly
  asks to unstage them.
- Preserve work already present in the checkout and index. Push branches,
  change tags, and publish releases only when the user explicitly asks.

## Development

- Use `uv` and the lockfile for Python development. Keep CPython 3.10–3.14 and
  the shared C++20 core in mind when changing packaging or conversion behavior.
- Run the affected pytest or CTest suite. Use fixtures that exercise the
  conversion behavior or failure path being changed.
- Use patch-based edits and UTF-8 without a BOM with LF line endings. On Windows,
  follow the local RTK shell guidance when it is available. Use plain commands
  in contributor-facing documentation.

## Releases

- Review `CHANGELOG.md` before handing off each branch. Add a short note under
  `Unreleased` for changes that matter to users or contributors, including new
  guides, benchmarks, CI checks, and major changes to the code structure.
  Skip routine cleanup and group related changes in one entry.
- Include the version bump, lockfile and release notes in the same commit
  as the last change for the release. Use that change's pull request and
  mention the target version in its description. Keep earlier pull requests
  on the current version with their notes under `Unreleased`.
- Use SemVer. Choose PATCH for compatible fixes and release workflow changes,
  MINOR for backward-compatible features, and MAJOR for breaking changes.
- Update the version in `pyproject.toml` and run `uv lock` to refresh `uv.lock`.
  Move the prepared changelog notes into the matching version section, date it
  by its latest included change, and update the comparison links.
- Keep changelog notes in English. Use dated `## [X.Y.Z] - YYYY-MM-DD`
  headings, group changes by outcome, and add version comparison links.
- Successful CI on `master` tags a new package version as `vX.Y.Z`. Publish the
  GitHub Release after the production PyPI upload succeeds.
