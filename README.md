# stl2obj

Convert STL to OBJ and OBJ to binary STL using a C++20 extension. The Python package also switches between ASCII and binary STL. Desktop release wheels target standard CPython 3.10–3.14 on Linux x86-64 and ARM64, Windows x64, and macOS Intel and Apple Silicon.

## Install

```sh
python -m pip install stl2obj
```

Building from source requires a C++20 compiler and Python development headers for your interpreter. The macOS deployment target defaults to 11.0.

## Convert a mesh

```python
from pathlib import Path
from stl2obj import convert, stl_mode_converter

convert(Path("mesh.stl"), Path("mesh.obj"))
convert("mesh.obj", "roundtrip.stl")
stl_mode_converter("mesh.stl", "other.stl", mode="AUTO")
```

`convert()` is quiet by default. Pass `debug=True` to print native status output. The original `Stl2Obj().convert()` method still defaults to `debug=True`.

`ASCII` and `BIN` specify the **input** type for `stl_mode_converter`. `AUTO` detects the input. The output uses the opposite STL encoding. `progress_callback` receives increments of `1`. When supplied, `callback(code)` receives `0` for success, `1` for STL failures or `-1` for OBJ → STL failures. Without a completion callback, conversion failures raise an exception. For details on argument errors and callback exceptions, see the [API documentation](https://github.com/Neizvestnyj/stl-to-obj/blob/master/docs/source/usage.rst).

The package converts polygonal geometry. STL stores triangles and facet normals, so OBJ texture coordinates, materials, vertex normals, and grouping information are omitted in the resulting STL. OBJ polygons must be simple and planar. Conversions preserve world coordinates and winding. The STL reader checks the full binary layout, including files with a `solid` header. Completed files replace their destination only after successful writing.

### Convert in memory

```python
from stl2obj import convert_bytes, transcode_stl_bytes

obj_bytes = convert_bytes(stl_bytes, "stl", "obj")
binary_stl = convert_bytes(obj_bytes, "obj", "stl")
ascii_stl = transcode_stl_bytes(binary_stl, mode="BIN")
```

The in-memory functions accept `bytes` or `memoryview` and return `bytes` without creating files. Format names are case-insensitive. STL input is detected automatically by `convert_bytes()`, and `transcode_stl_bytes()` accepts the same input modes as `stl_mode_converter()`.

## Command line

```sh
stl2obj mesh.stl mesh.obj
stl2obj mesh.obj roundtrip.stl
stl2obj --mode AUTO mesh.stl other.stl
```

`python -m stl2obj` accepts the same arguments. Without `--mode`, the path extensions select STL → OBJ or OBJ → binary STL. Use `--mode AUTO`, `--mode ASCII`, or `--mode BIN` to convert between STL encodings. The mode describes the input, and the output uses the opposite encoding. The command is quiet on success and prints errors to stderr. Exit statuses are `0` for success, `1` for a conversion error, and `2` for invalid command usage.

## Develop and test

Install [uv](https://docs.astral.sh/uv/getting-started/installation/), CMake 3.20 or newer, and a C++20 compiler. On Windows, use the x64 Visual Studio developer shell. Use `--config Release` also with the Visual Studio CMake generator.

```sh
uv sync --locked
uv run --locked pytest
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release
ctest --test-dir build/native -C Release --output-on-failure
uv build
uv run --locked --no-default-groups --group docs sphinx-build --fail-on-warning --builder html docs/source build/docs
```

The standalone native executable takes two paths, for example `stl2obj mesh.stl mesh.obj`. It reports argument and conversion errors through its exit status and stderr. The [example script](https://github.com/Neizvestnyj/stl-to-obj/blob/master/examples/base_example/main.py) also accepts two paths. [Test geometries and credits](https://github.com/Neizvestnyj/stl-to-obj/blob/master/tests/fixtures/external/README.md)

### Fuzz the parsers

On Linux, use Clang with the compiler-rt runtimes to run the STL and OBJ fuzz targets.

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

## Android

The [local python-for-android recipe](https://github.com/Neizvestnyj/stl-to-obj/tree/master/recipes/android/stl2obj) is paired with an [ARM64 Kivy example](https://github.com/Neizvestnyj/stl-to-obj/tree/master/examples/kivy_example). Use [Buildozer's Android prerequisites](https://buildozer.readthedocs.io/en/latest/installation.html) on Linux. For a build from your current checkout, run these commands from the repository root.

```sh
repo_root="$PWD"
cd examples/kivy_example
android_build_dir="$(mktemp -d)"
P4A_stl2obj_DIR="$repo_root" BUILDOZER_BUILD_DIR="$android_build_dir" \
  uvx --python 3.12 --from buildozer==1.6.0 buildozer android debug
```

Keep that build directory outside the checkout when using a local source copy, and use a fresh directory after editing native sources. From a published tag, the demo can build with its default recipe URL. It creates `sample.stl` and `sample.obj` in its app data directory so you can test both directions without copying external files. The [iOS recipe](https://github.com/Neizvestnyj/stl-to-obj/tree/master/recipes/ios/stl2obj) is experimental.

If Buildozer's SDK download fails, use the [current Android command-line tools](https://developer.android.com/tools/sdkmanager) to install `platform-tools`, `platforms;android-36`, and `build-tools;36.0.0`. Set `android.sdk_path` to that SDK and `android.skip_update = True` in the example's spec. Buildozer 1.6.0 looks for `tools/bin/sdkmanager` under the SDK directory, so point that path to `cmdline-tools/latest/bin/sdkmanager` if needed.

## Release and credits

Collect changes under `Unreleased` in [`CHANGELOG.md`](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CHANGELOG.md).
To prepare a release, update `pyproject.toml` and `uv.lock`, and move the notes to the dated version section.
Successful CI on `master` tags the tested commit for a new version and starts the release workflow.
The release workflow verifies the source distribution and the installed wheels, uploads to PyPI through Trusted Publishing,
and publishes the GitHub Release with the version comparison link and changelog notes.

If the tag was created but the release workflow did not start, rerun **Prepare production release**. If the GitHub Release
job fails after a successful PyPI upload, rerun that job. Manual runs still support build-only rehearsals and TestPyPI.

Project by [Neizvestnyj](https://github.com/Neizvestnyj), with historical contributions from [psychowasp](https://github.com/psychowasp), [Amir Baserinia](https://github.com/baserinia) and [psaghelyi](https://github.com/psaghelyi). The original native implementation drew on [baserinia/stl2obj](https://github.com/baserinia/stl2obj) and [psaghelyi/obj2stl](https://github.com/psaghelyi/obj2stl). The current codecs replace those historical implementations.

stl2obj is available under the [MIT License](https://github.com/Neizvestnyj/stl-to-obj/blob/master/LICENSE).
The Android example includes [Kivy code under MIT](https://github.com/Neizvestnyj/stl-to-obj/blob/master/examples/kivy_example/KIVY-LICENSE.txt).
