# Changelog

Use [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).
Date each version by its latest included change. Version links show the corresponding changes.

## [1.0.1] - 2026-12-13

### Added

- Publish a GitHub Release with changelog notes and a PyPI link after a successful PyPI upload.

### Changed

- Run CI once per pull request and report one check for the test matrix, sanitizers, and documentation build.
- Group changelog entries by release date and change type, with links to compare versions.
- Document branch naming and English commit and pull request conventions in `AGENTS.md`.

## [1.0.0] - 2026-12-13

### Added

- Support CPython 3.10–3.14 with wheels for Linux, macOS, and Windows.
- Support relative OBJ indices and triangulate simple, planar concave faces. Read OBJ comments without treating them as face indices.
- Preserve the `Stl2Obj` Python API and support path-like inputs, Unicode paths, and conversion-local progress callbacks.
- Add CTest, pytest, and regression fixtures for actual meshes.
- Automate wheel validation and tagged releases through PyPI Trusted Publishing.

### Changed

- Share a C++20 core between the Python package and native CLI.
- Update the Android recipe.

### Fixed

- Preserve vertex coordinates and face winding in both conversion directions. Fix the X/Z swap in STL-to-OBJ conversion and the coordinate shift applied to OBJ meshes with negative coordinates.
- Detect binary STL by its structure, including files with a `solid` header. Validate ASCII and binary STL and preserve the original destination on failure.

[1.0.1]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.3...v1.0.0
