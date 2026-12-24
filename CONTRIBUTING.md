# Contributing

## Build and test

Install [uv](https://docs.astral.sh/uv/), CMake 3.20 or later and a C++20
compiler. Run the tests from the repository root. On Windows, use an x64
Visual Studio developer shell.

```sh
uv sync --locked
uv run --locked pytest

cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
```

Building the HTML docs requires Python 3.13 or later. The following
commands use the same Python version as CI and write the docs to
`build/docs` and the Python distributions to `dist`.

```sh
uv run --locked --python 3.14 --no-default-groups --group docs sphinx-build --fail-on-warning --builder html docs/source build/docs
uv build --python 3.14
```

## Code checks

```sh
uv run --locked --group quality ruff check stl2obj tests/python tests/typing benchmarks
uv run --locked --group quality mypy tests/typing/public_api.py
```

When a public signature changes, update the calls in
[`tests/typing/public_api.py`](tests/typing/public_api.py). Mypy checks them
without running any conversions.

For C++ changes, use Clang 21. On Ubuntu, install `clang-format-21` and
`clang-tidy-21`. From the repository root, check your branch against `master`.

```sh
base=$(git merge-base master HEAD)
git clang-format-21 --binary clang-format-21 --extensions cpp,h --diff "$base" HEAD -- stl2obj/src tests/cpp
cmake -S . -B build/quality -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
git ls-files -z 'stl2obj/src/*.cpp' 'tests/cpp/*.cpp' | xargs -0 clang-tidy-21 -p build/quality --quiet
```

CI checks formatting on changed lines and throughout new files. It reports
existing clang-tidy warnings and treats `bugprone-*` warnings on changed
lines as errors.

## Benchmarks

Run the harness tests and save a baseline before changing the converter.

```sh
uv run --locked pytest -q benchmarks
uv run --locked python -m benchmarks.run --triangles 100000 --repeat 5 --json build/baseline.json
```

After rebuilding the extension, repeat the run on the same machine with
`--json build/after.json`. Compare rows with the same mesh layout, operation
and API. See the [benchmark guide](benchmarks/README.md) for how the runner
measures time and peak memory.

## Pull requests

Branch from `master`. Pick a prefix (`feature/`, `enhancement/`, `refactor/`,
`bugfix/` or `hotfix/`) and a short lowercase name. Include the issue number
if there is one, as in `bugfix/42-fix-negative-obj-indices`.

If you change how a mesh converts, include a small fixture that reproduces
the case.

Summarize changes that matter to users or contributors under `Unreleased`
in the [changelog](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CHANGELOG.md).
Include new guides, benchmarks, CI checks, and major changes to the code structure.

Write commit headers and pull requests in English. Use Conventional Commits
and keep headers to 72 characters. Leave test results and skip counts out of
the pull request description.

## Fuzzing

On Linux, build the parser fuzz targets with Clang and compiler-rt.

```sh
cmake -S . -B build/fuzz -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DBUILD_TESTING=OFF -DSTL2OBJ_BUILD_FUZZERS=ON
cmake --build build/fuzz --parallel --target stl2obj_fuzz_stl stl2obj_fuzz_obj
corpus=$(mktemp -d)
mkdir "$corpus/stl" "$corpus/obj"
cp tests/fixtures/triangle-ascii.stl tests/fixtures/triangle-binary.stl "$corpus/stl/"
cp tests/fixtures/triangle.obj "$corpus/obj/"
build/fuzz/tests/fuzz/stl2obj_fuzz_stl -max_total_time=30 -max_len=16384 -timeout=10 \
  -artifact_prefix="$corpus/" "$corpus/stl"
build/fuzz/tests/fuzz/stl2obj_fuzz_obj -max_total_time=30 -max_len=16384 -timeout=10 \
  -artifact_prefix="$corpus/" "$corpus/obj"
```

## Optional corpus tests

Two tests use larger models that aren't in the repository. Follow the
[download instructions](https://github.com/Neizvestnyj/stl-to-obj/blob/master/tests/fixtures/external/README.md)
and put `bennu.stl` and `washington.obj` in the same directory.

```sh
STL2OBJ_MESH_CORPUS=/path/to/corpus uv run --locked pytest tests/python/test_mesh_fixtures.py
```
