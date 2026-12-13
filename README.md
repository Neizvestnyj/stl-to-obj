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
from stl2obj import Stl2Obj

converter = Stl2Obj()
converter.convert(Path("mesh.stl"), Path("mesh.obj"), debug=False)
converter.convert("mesh.obj", "roundtrip.stl", debug=False)
converter.stl_mode_converter("mesh.stl", "other.stl", mode="AUTO")
```

`ASCII` and `BIN` specify the **input** type for `stl_mode_converter`. `AUTO` detects the input. The output uses the opposite STL encoding. `progress_callback` receives increments of `1`. When supplied, `callback(code)` receives `0` for success, `1` for STL failures or `-1` for OBJ → STL failures. Without a completion callback, conversion failures raise an exception. See the [API documentation](https://github.com/Neizvestnyj/stl-to-obj/blob/v1.0.0/docs/source/usage.rst) for argument errors and callback exceptions.

The package converts polygonal geometry. STL stores triangles and facet normals, so OBJ texture coordinates, materials, vertex normals, and grouping information are omitted in the resulting STL. OBJ polygons must be simple and planar. Conversions preserve world coordinates and winding. The STL reader checks the full binary layout, including files with a `solid` header. Completed files replace their destination only after successful writing.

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

The native executable takes two paths, for example `stl2obj mesh.stl mesh.obj`. It reports argument and conversion errors through its exit status and stderr. The [example script](https://github.com/Neizvestnyj/stl-to-obj/blob/v1.0.0/examples/base_example/main.py) also accepts two paths. [Test geometries and credits](https://github.com/Neizvestnyj/stl-to-obj/blob/v1.0.0/tests/fixtures/external/README.md)

## Android

The [local python-for-android recipe](https://github.com/Neizvestnyj/stl-to-obj/tree/v1.0.0/recipes/android/stl2obj) is paired with an [ARM64 Kivy example](https://github.com/Neizvestnyj/stl-to-obj/tree/v1.0.0/examples/kivy_example). Use [Buildozer's Android prerequisites](https://buildozer.readthedocs.io/en/latest/installation.html) on Linux. For a build from your current checkout, run these commands from the repository root.

```sh
repo_root="$PWD"
cd examples/kivy_example
android_build_dir="$(mktemp -d)"
P4A_stl2obj_DIR="$repo_root" BUILDOZER_BUILD_DIR="$android_build_dir" \
  uvx --python 3.12 --from buildozer==1.6.0 buildozer android debug
```

Keep that build directory outside the checkout when using a local source copy, and use a fresh directory after editing native sources. From a published tag, the demo can build with its default recipe URL. It creates `sample.stl` and `sample.obj` in its app data directory so you can test both directions without copying external files. The [iOS recipe](https://github.com/Neizvestnyj/stl-to-obj/tree/v1.0.0/recipes/ios/stl2obj) is experimental.

If Buildozer's SDK download fails, use the [current Android command-line tools](https://developer.android.com/tools/sdkmanager) to install `platform-tools`, `platforms;android-36`, and `build-tools;36.0.0`. Set `android.sdk_path` to that SDK and `android.skip_update = True` in the example's spec. Buildozer 1.6.0 looks for `tools/bin/sdkmanager` under the SDK directory, so point that path to `cmdline-tools/latest/bin/sdkmanager` if needed.

## Release and credits

The release workflow verifies the source distribution and the installed wheels. Add a dated section for the version to
[`CHANGELOG.md`](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CHANGELOG.md) before pushing its matching tag,
such as `v1.0.0`. After one-time Trusted Publishing setup, the workflow uploads to PyPI and publishes a GitHub Release
with the changelog notes and a PyPI link. If the GitHub Release job fails, rerun that job to reuse the successful PyPI
upload. The manual workflow supports a build-only rehearsal and a separate TestPyPI environment.

Project by [Neizvestnyj](https://github.com/Neizvestnyj), with historical contributions from [psychowasp](https://github.com/psychowasp), [Amir Baserinia](https://github.com/baserinia) and [psaghelyi](https://github.com/psaghelyi). The original native implementation drew on [baserinia/stl2obj](https://github.com/baserinia/stl2obj) and [psaghelyi/obj2stl](https://github.com/psaghelyi/obj2stl). The current codecs replace those historical implementations. See [LICENSE](https://github.com/Neizvestnyj/stl-to-obj/blob/v1.0.0/LICENSE).
