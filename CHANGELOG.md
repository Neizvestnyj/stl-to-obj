# Changelog

## 1.0.0

- Support CPython 3.10–3.14 with wheels for Linux, macOS, and Windows.
- Preserve vertex coordinates and face winding in both conversion directions. Fix the X/Z swap in STL-to-OBJ conversion and the coordinate shift applied to OBJ meshes with negative coordinates.
- Detect binary STL by its structure, including files with a `solid` header. Validate ASCII and binary STL and preserve the original destination on failure.
- Support relative OBJ indices and triangulate simple, planar concave faces. Read OBJ comments without treating them as face indices.
- Preserve the `Stl2Obj` Python API and support path-like inputs, Unicode paths, and conversion-local progress callbacks.
- Share a C++20 core between the Python package and native CLI. Add CTest, pytest, and regression fixtures for actual meshes.
- Update the Android recipe and automate wheel validation and tagged releases through PyPI Trusted Publishing.
