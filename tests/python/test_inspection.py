from dataclasses import FrozenInstanceError
from pathlib import Path
from struct import pack

import pytest

from stl2obj import (
    ConversionLimits,
    DegenerateFaceError,
    EmptyMeshError,
    InvalidMeshError,
    MeshInfo,
    ResourceLimitError,
    UnsupportedFormatError,
    inspect_mesh,
    inspect_mesh_bytes,
)


FIXTURES = Path(__file__).resolve().parents[1] / "fixtures"


def test_bounds(tmp_path, monkeypatch):
    data = b"v 1 2 4\nv 5 2 4\nv 1 8 4\nv 100 200 300\nf 1 2 3\n"
    monkeypatch.chdir(tmp_path)
    info = inspect_mesh_bytes(data, "OBJ")
    assert info.bounds == ((1, 2, 4), (5, 8, 4))
    assert (info.dimensions, info.triangles, info.file_size) == (
        (4, 6, 0),
        1,
        len(data),
    )
    assert info.encoding is None and not list(tmp_path.iterdir())
    path = tmp_path / "тест.OBJ"
    path.write_bytes(data)
    assert inspect_mesh(path) == info
    assert inspect_mesh_bytes(b"", "obj").bounds is None


@pytest.mark.parametrize("encoding", ["ascii", "binary"])
def test_stl_path_and_bytes(encoding):
    source = FIXTURES / f"triangle-{encoding}.stl"
    data = source.read_bytes()
    expected = MeshInfo(
        "stl", encoding, len(data), 1, ((1, 2, 4), (5, 8, 4)), (4, 6, 0)
    )
    assert inspect_mesh(source, strict=True) == expected
    assert (
        inspect_mesh_bytes(memoryview(data[::-1])[::-1], "STL", strict=True) == expected
    )
    with pytest.raises(FrozenInstanceError):
        expected.triangles = 2
    assert not hasattr(expected, "__dict__")


def test_multiple_solids():
    source = FIXTURES / "external" / "multiple_solids.stl"
    info = inspect_mesh(source)
    assert info == inspect_mesh_bytes(source.read_bytes(), "stl")
    assert info.encoding == "ascii"
    assert info.triangles == 8
    with pytest.raises(ResourceLimitError) as error:
        inspect_mesh(source, limits=ConversionLimits(max_triangles=7))
    assert (error.value.limit, error.value.observed) == ("max_triangles", 8)


def test_empty_geometry():
    source = FIXTURES / "empty.obj"
    expected = MeshInfo("obj", None, len(source.read_bytes()), 0, None, None)
    assert inspect_mesh(source) == expected
    assert inspect_mesh_bytes(source.read_bytes(), "obj") == expected
    with pytest.raises(EmptyMeshError, match="Mesh contains no triangles"):
        inspect_mesh(source, strict=True)
    for data, encoding in [
        (b"solid mesh\nendsolid mesh\n", "ascii"),
        (bytes(84), "binary"),
    ]:
        assert inspect_mesh_bytes(data, "stl") == MeshInfo(
            "stl", encoding, len(data), 0, None, None
        )
        with pytest.raises(EmptyMeshError, match="Mesh contains no triangles"):
            inspect_mesh_bytes(data, "stl", strict=True)


def test_concave_obj():
    data = b"v 0 0 1\nv 4 0 1\nv 4 4 1\nv 2 2 1\nv 0 4 1\nf -5 -4 -3 -2 -1\n"
    info = inspect_mesh_bytes(data, "obj", strict=True)
    assert info.triangles == 3
    assert info.bounds == ((0, 0, 1), (4, 4, 1))
    assert info.dimensions == (4, 4, 0)
    with pytest.raises(ResourceLimitError) as error:
        inspect_mesh_bytes(data, "obj", limits=ConversionLimits(max_face_vertices=4))
    assert (error.value.limit, error.value.maximum, error.value.observed) == (
        "max_face_vertices",
        4,
        5,
    )


def test_finite_float32_extremes():
    extent = float.fromhex("0x1.fffffep127")
    data = bytes(80) + pack(
        "<I12fH", 1, 0, 0, 1, -extent, 0, 0, extent, 0, 0, 0, 1, 0, 0
    )
    info = inspect_mesh_bytes(data, "stl", strict=True)
    assert info.bounds == ((-extent, 0, 0), (extent, 1, 0))
    assert info.dimensions == (2 * extent, 1, 0)


@pytest.mark.parametrize("encoding", ["ascii", "binary"])
def test_corrupt_stl(encoding, tmp_path):
    source = FIXTURES / f"triangle-{encoding}.stl"
    data = source.read_bytes()
    corrupt = (
        data[:-1] if encoding == "binary" else data.replace(b"endfacet", b"INVALID")
    )
    destination = tmp_path / "corrupt.stl"
    destination.write_bytes(corrupt)
    with pytest.raises(InvalidMeshError) as path_error:
        inspect_mesh(destination)
    with pytest.raises(InvalidMeshError) as bytes_error:
        inspect_mesh_bytes(corrupt, "stl")
    assert str(path_error.value) == str(bytes_error.value)


def test_degenerate_stl_and_later_syntax_error():
    source = FIXTURES / "triangle-ascii.stl"
    data = source.read_bytes().replace(b"vertex 5 2 4", b"vertex 1 2 4")
    assert inspect_mesh_bytes(data, "stl").triangles == 1
    with pytest.raises(
        DegenerateFaceError, match="Mesh contains a degenerate triangle"
    ):
        inspect_mesh_bytes(data, "stl", strict=True)
    with pytest.raises(InvalidMeshError, match="Expected another 'solid'"):
        inspect_mesh_bytes(data + b"bad", "stl", strict=True)


@pytest.mark.parametrize("format", ["obj", "stl"])
def test_byte_budget_path_and_memory(format):
    source = FIXTURES / ("triangle.obj" if format == "obj" else "triangle-binary.stl")
    data = source.read_bytes()
    size = len(data)
    exact = ConversionLimits(max_input_bytes=size)
    assert inspect_mesh(source, limits=exact) == inspect_mesh_bytes(
        data, format, limits=exact
    )
    over = ConversionLimits(max_input_bytes=size - 1)
    with pytest.raises(ResourceLimitError) as path_error:
        inspect_mesh(source, limits=over)
    with pytest.raises(ResourceLimitError) as bytes_error:
        inspect_mesh_bytes(memoryview(data), format, limits=over)
    for error in (path_error.value, bytes_error.value):
        assert (error.limit, error.maximum, error.observed) == (
            "max_input_bytes",
            size - 1,
            size,
        )


def test_inspection_arguments(tmp_path):
    with pytest.raises(TypeError, match="format must be a string"):
        inspect_mesh_bytes(b"", None)
    with pytest.raises(TypeError, match="data must be bytes or memoryview"):
        inspect_mesh_bytes(bytearray(), "obj")
    with pytest.raises(TypeError, match="strict must be a bool"):
        inspect_mesh_bytes(b"", "obj", strict=1)
    with pytest.raises(TypeError, match="limits must be ConversionLimits or None"):
        inspect_mesh_bytes(b"", "obj", limits={})
    for format in ("ply", ".obj"):
        with pytest.raises(UnsupportedFormatError):
            inspect_mesh_bytes(b"", format)
    with pytest.raises(FileNotFoundError):
        inspect_mesh(tmp_path / "missing.obj")
    path = tmp_path / "mesh.ply"
    path.touch()
    with pytest.raises(UnsupportedFormatError):
        inspect_mesh(path)
