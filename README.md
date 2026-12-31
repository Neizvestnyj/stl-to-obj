# stl2obj

Convert between STL and Wavefront OBJ with a [Python API](https://stl-to-obj.readthedocs.io/en/latest/)
and a standalone C++20 CLI.

[![PyPI version](https://img.shields.io/pypi/v/stl2obj)](https://pypi.org/project/stl2obj/)
[![Python versions](https://img.shields.io/pypi/pyversions/stl2obj)](https://pypi.org/project/stl2obj/)
[![Documentation](https://img.shields.io/readthedocs/stl-to-obj?label=Documentation)](https://stl-to-obj.readthedocs.io/en/latest/)
[![CI status](https://github.com/Neizvestnyj/stl-to-obj/actions/workflows/ci.yml/badge.svg)](https://github.com/Neizvestnyj/stl-to-obj/actions/workflows/ci.yml)
[![MIT license](https://img.shields.io/github/license/Neizvestnyj/stl-to-obj)](https://github.com/Neizvestnyj/stl-to-obj/blob/master/LICENSE)

## Quick start

```sh
python -m pip install stl2obj
```

```python
from stl2obj import convert

convert("model.stl", "model.obj")
convert("model.obj", "roundtrip.stl")
```

`convert` picks the format from the file extension. Use separate input and
output files. An existing output file stays intact if conversion fails.

For data in memory, pass `bytes` or a `memoryview` to `convert_bytes`.

```python
from pathlib import Path
from stl2obj import convert_bytes

stl = Path("model.stl").read_bytes()
obj = convert_bytes(stl, "stl", "obj")
```

To check the triangle count and dimensions without writing a file, use
[`inspect_mesh`](https://stl-to-obj.readthedocs.io/en/latest/usage.html#mesh-inspection).

```python
from stl2obj import inspect_mesh

info = inspect_mesh("model.stl")
print(info.triangles, info.dimensions)
```

## Command line

The Python package installs the `stl2obj` command.

```sh
stl2obj model.stl model.obj
stl2obj model.stl exact.obj --weld-tolerance 0
stl2obj model.obj roundtrip.stl --strict
python -m stl2obj --mode AUTO model.stl other.stl
```

The last command converts ASCII STL to binary or binary STL to ASCII.
The [standalone C++ executable](https://stl-to-obj.readthedocs.io/en/latest/installation.html#standalone-cli)
takes just two paths, for example `build/native/stl2obj model.stl model.obj`.

## What changes during conversion?

STL stores triangles, so this six-sided OBJ face becomes four triangles.

![An L-shaped OBJ face with six vertices split into four STL triangles](https://raw.githubusercontent.com/Neizvestnyj/stl-to-obj/master/docs/source/_static/obj-triangulation.png)

| Operation | Result |
| --- | --- |
| STL to OBJ | Reads ASCII or binary STL. Combines all `solid` blocks into one object. Use `weld_tolerance` to control which vertices share an index. |
| OBJ to STL | Accepts simple planar polygons and negative indices. Writes binary STL with normals computed from vertex order. Drops OBJ normals, textures, materials and groups. |
| STL to STL | Keeps facet normals. Use `AUTO` to detect the input encoding or specify `ASCII` or `BIN`. |
| Mesh inspection | `inspect_mesh` reads a path. `inspect_mesh_bytes` reads a buffer. Both measure the triangles before vertex welding. |
| All conversions | Pass `strict=True` in Python or `--strict` in the Python CLI to reject empty meshes and triangles with zero area. |
| Python API | Set [conversion limits](https://stl-to-obj.readthedocs.io/en/latest/usage.html#conversion-limits) on input size, vertices, triangles or vertices per OBJ face. |

By default, OBJ export can merge vertices within 0.0001 model units.
To preserve smaller gaps, pass `weld_tolerance=0` to `convert` or `convert_bytes`.
Only positions that match after conversion to float32 will share an index.
Use `weld_tolerance=None` (`--weld-tolerance off`) for three new vertices per triangle.

## Benchmarks

Both binary STL files contain 100,000 triangles. The grid shares corners
and produces 50,449 OBJ vertices. The independent triangles produce 300,000.

| STL to OBJ | Python API | Median time | Peak memory |
| --- | --- | ---: | ---: |
| Grid | `convert` | 145 ms | 39.6 MiB |
| Grid | `convert_bytes` | 133 ms | 53.8 MiB |
| Independent triangles | `convert` | 636 ms | 67.5 MiB |
| Independent triangles | `convert_bytes` | 693 ms | 85.9 MiB |

Each row covers five runs of stl2obj 1.2.0 on Windows 11 with CPython
3.14.6 and an AMD Ryzen 9 9900X3D. Peak memory includes the Python process.
See [how to reproduce the measurements](https://github.com/Neizvestnyj/stl-to-obj/blob/master/benchmarks/README.md).

## Supported platforms

Wheels are available for CPython 3.10–3.14 on Linux (x86-64 and ARM64),
Windows (x64) and macOS (Intel and Apple Silicon). The package has no
third-party Python runtime dependencies. Source builds need a C++20
compiler and Python development headers.

For Android, see the [Kivy example](https://stl-to-obj.readthedocs.io/en/latest/android.html).

## Documentation

- [Callbacks and errors](https://stl-to-obj.readthedocs.io/en/latest/usage.html#callbacks-and-errors) and [batch processing](https://stl-to-obj.readthedocs.io/en/latest/production.html)
- [How the converter works](https://stl-to-obj.readthedocs.io/en/latest/architecture.html) and [how to build and test it](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CONTRIBUTING.md)
- [Changelog](https://github.com/Neizvestnyj/stl-to-obj/blob/master/CHANGELOG.md) and [release guide](https://github.com/Neizvestnyj/stl-to-obj/blob/master/RELEASING.md)

## Credits and license

[Neizvestnyj](https://github.com/Neizvestnyj) maintains stl2obj.
[psychowasp](https://github.com/psychowasp), [Amir Baserinia](https://github.com/baserinia)
and [psaghelyi](https://github.com/psaghelyi) contributed to earlier versions.
The original converters drew on [baserinia/stl2obj](https://github.com/baserinia/stl2obj)
and [psaghelyi/obj2stl](https://github.com/psaghelyi/obj2stl).
Both codecs have since been rewritten.

stl2obj uses the [MIT license](https://github.com/Neizvestnyj/stl-to-obj/blob/master/LICENSE).
The Android example includes [Kivy code under MIT](https://github.com/Neizvestnyj/stl-to-obj/blob/master/examples/kivy_example/KIVY-LICENSE.txt).
