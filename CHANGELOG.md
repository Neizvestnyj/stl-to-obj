# Changelog

Use [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).
Date each version by its latest included change. Version links show the corresponding changes.

## [Unreleased]

### Added

- Inspect STL and OBJ files or buffers with `inspect_mesh` and `inspect_mesh_bytes`. Both return the format, encoding, input size, triangle count, bounds and dimensions without writing a file.

## [1.4.0] - 2026-12-28

### Added

- Pass `strict=True` in Python or `--strict` in the Python CLI to reject empty meshes and zero-area triangles. Catch `InvalidMeshError` and `UnsupportedFormatError` separately or keep using `ValueError`.
- Use `ConversionLimits` in Python to cap input bytes, vertices, triangles and vertices per OBJ face. `ResourceLimitError` reports which limit was exceeded, its maximum and the observed count.

## [1.3.0] - 2026-12-25

### Added

- Control vertex welding during STL to OBJ conversion with `weld_tolerance` in Python or `--weld-tolerance` in the Python CLI. The default remains 0.0001 model units.
- Document batch conversion, upload validation, and Android integration.
- Add local benchmarks for conversion time and peak memory use with the file and bytes APIs.
- Run Ruff and mypy in CI for Python code and type hints, and clang-format and clang-tidy for C++.

### Changed

- Move polygon triangulation and vertex welding into separate C++ modules with dedicated tests. OBJ conversion behavior stays the same.
- Use the same mesh representation and conversion options for files and in-memory buffers in the C++ core.
- Require Python 3.13 or later to build the documentation. The package still supports Python 3.10 and later.

### Security

- Update Docutils to 0.23.2 in the development and documentation environments to address [CVE-2026-144963](https://github.com/advisories/GHSA-c3cf-rq9c-2hg9).

### Fixed

- Clarify when STL to OBJ conversion merges nearby vertices and which CLI supports `--mode`.

## [1.2.0] - 2026-12-14

### Added

- Convert STL and OBJ meshes or switch STL encodings directly in memory with `convert_bytes()` and `transcode_stl_bytes()`.
- Run coverage-guided fuzzing for the native STL and OBJ parsers with AddressSanitizer and UndefinedBehaviorSanitizer in CI.

### Changed

- Use a small cube in ASCII STL, binary STL, and OBJ for the sample meshes.
- Start GitHub Release notes with the version comparison link.
- Release stl2obj under the MIT License and include the Kivy example's license notice.

### Fixed

- Publish the GitHub Release after a successful PyPI upload when the release reuses an existing master CI result.

## [1.1.0] - 2026-12-13

### Added

- Add module-level `convert()` and `stl_mode_converter()` functions. The module-level `convert()` is quiet by default.
- Install the `stl2obj` command and support `python -m stl2obj`. Use `--mode` to select the input encoding for STL-to-STL conversion.
- Ship PEP 561 type information for the Python API, including the native `Stl2Obj` class.
- Tag new package versions after successful CI on `master`, and publish release notes on GitHub after PyPI.

### Changed

- Document the new API and command, update README links to follow `master`, and add PyPI keywords for 3D printing, CAD, and geometry.
- Report one CI check for the test matrix, sanitizers, and documentation build.
- Collect changelog entries under `Unreleased` and link each release to the previous published tag.
- Document branch naming and English commit and pull request conventions in `AGENTS.md`.

### Fixed

- Restore Read the Docs builds from the locked documentation dependencies.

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

## [0.3] - 2022-08-14

### Added

- Convert OBJ meshes to STL through the Python API and the native executable.

### Changed

- Update the examples for conversion in both directions.

## [0.2.2] - 2022-08-07

### Changed

- Run conversions in daemon threads in the Kivy example so a conversion in progress does not hold the app open.

### Fixed

- Fix Python progress callback calls and defer the completion callback until the final conversion step when converting ASCII STL to OBJ.

## [0.2.1] - 2022-08-07

### Changed

- Reduce the source distribution size and remove the `setuptools_scm` build dependency.
- Remove the Python 3.11 classifier.

## [0.2] - 2022-08-07

### Added

- Convert between ASCII and binary STL with `stl_mode_converter()`.
- Add Sphinx documentation for installation, usage, and examples.

### Changed

- Build Linux and macOS distribution artifacts in a dedicated workflow.
- Update the package's PyPI keywords and classifiers.

## [0.2.dev0] - 2022-08-07

### Added

- Publish a development preview of 0.2 on PyPI.

## [0.1] - 2022-08-03

### Added

- Publish the first PyPI release with STL-to-OBJ conversion through a Cython extension backed by C++.
- Provide Python callbacks for conversion progress and completion.

[Unreleased]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.4.0...master
[1.4.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.3.0...v1.4.0
[1.3.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.2.0...v1.3.0
[1.2.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.1.0...v1.2.0
[1.1.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.3...v1.0.0
[0.3]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.2.2...0.3
[0.2.2]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.2.1...0.2.2
[0.2.1]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.2...0.2.1
[0.2]: https://github.com/Neizvestnyj/stl-to-obj/compare/0.1...0.2
[0.2.dev0]: https://pypi.org/project/stl2obj/0.2.dev0/
[0.1]: https://github.com/Neizvestnyj/stl-to-obj/tree/0.1
