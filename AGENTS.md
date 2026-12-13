# stl2obj contributor instructions

## Git workflow

- Start task branches from `master`. Use `feature/` for new functionality,
  `enhancement/` for improvements, `refactor/` for internal restructuring,
  `bugfix/` for fixes, and `hotfix/` for urgent fixes.
- Use a short lowercase kebab-case description. Prefix it with the GitHub issue
  number when there is one, for example `bugfix/42-fix-negative-obj-indices`.
- Leave commits to the maintainer. Propose English Conventional Commit headers
  of at most 72 characters, for example `ci: publish GitHub releases after PyPI`.
- Write all pull request titles and descriptions in English.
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

- Use SemVer. Use PATCH for compatible fixes and release workflow changes,
  MINOR for backward-compatible features, and MAJOR for breaking changes.
- Keep the version aligned in `pyproject.toml`, `uv.lock`, and `CHANGELOG.md`.
  While working on the same release, update its section and date it by the
  latest change included in that version.
- Keep changelog notes in English. Use dated `## [X.Y.Z] - YYYY-MM-DD`
  headings, group changes by outcome, and add version comparison links.
- Release from a `vX.Y.Z` tag that matches the package version. Publish the
  GitHub Release after the production PyPI upload succeeds.
