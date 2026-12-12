import hashlib
import math
import os
from pathlib import Path
import struct

import pytest

from stl2obj import Stl2Obj


FIXTURES = Path(__file__).resolve().parents[1] / "fixtures" / "external"


def binary_stl_triangles(path: Path):
    data = path.read_bytes()
    count = struct.unpack_from("<I", data, 80)[0]
    assert len(data) == 84 + 50 * count
    return tuple(
        values[3:12] for values in struct.iter_unpack("<12fH", memoryview(data)[84:])
    )


def ascii_stl_triangles(path: Path):
    values = []
    with path.open(encoding="ascii") as stream:
        for line in stream:
            fields = line.split()
            if fields and fields[0] == "vertex":
                assert len(fields) == 4
                values.extend(map(float, fields[1:]))
    assert len(values) % 9 == 0
    return tuple(tuple(values[i:i + 9]) for i in range(0, len(values), 9))


def obj_triangles(path: Path):
    vertices = []
    faces = []
    with path.open(encoding="utf-8-sig") as stream:
        for line in stream:
            fields = line.split("#", 1)[0].split()
            if not fields:
                continue
            if fields[0] == "v":
                vertices.append(tuple(map(float, fields[1:4])))
            elif fields[0] == "f":
                assert len(fields) == 4
                indices = [int(token.split("/", 1)[0]) for token in fields[1:]]
                assert all(1 <= index <= len(vertices) for index in indices)
                faces.append(tuple(value for index in indices for value in vertices[index - 1]))
    return tuple(faces)


def assert_mesh(actual, expected):
    assert len(actual) == len(expected)
    for index, (triangle, reference) in enumerate(zip(actual, expected)):
        assert all(
            math.isclose(value, target, rel_tol=1e-6, abs_tol=1e-4)
            for value, target in zip(triangle, reference)
        ), f"triangle {index} changed coordinates or winding"


def stl_round_trip(source: Path, expected, target: Path):
    converter = Stl2Obj()
    obj = target / "mesh.obj"
    binary = target / "roundtrip.stl"
    converter.convert(source, obj, debug=False)
    assert_mesh(obj_triangles(obj), expected)
    converter.convert(obj, binary, debug=False)
    assert_mesh(binary_stl_triangles(binary), expected)


def obj_round_trip(source: Path, expected, target: Path):
    converter = Stl2Obj()
    binary = target / "mesh.stl"
    obj = target / "roundtrip.obj"
    converter.convert(source, binary, debug=False)
    assert_mesh(binary_stl_triangles(binary), expected)
    converter.convert(binary, obj, debug=False)
    assert_mesh(obj_triangles(obj), expected)


def test_real_ascii_stl_multiple_solids(tmp_path):
    source = FIXTURES / "multiple_solids.stl"
    expected = ascii_stl_triangles(source)
    assert len(expected) == 8
    stl_round_trip(source, expected, tmp_path)


def test_real_obj_spot_mesh(tmp_path):
    source = FIXTURES / "spot_low_resolution.obj"
    expected = obj_triangles(source)
    assert len(expected) == 1654
    obj_round_trip(source, expected, tmp_path)


@pytest.mark.parametrize(
    ("name", "sha256", "count", "read", "round_trip"),
    [
        (
            "bennu.stl",
            "b73419a201cc41cf855197c4b1ffd263b961fa2535b0bf138705c6ec22acc187",
            49152,
            binary_stl_triangles,
            stl_round_trip,
        ),
        (
            "washington.obj",
            "0738810834680a80f2ec9f243094b075f36f5caddad2a75672fe784c7efdd1a9",
            150000,
            obj_triangles,
            obj_round_trip,
        ),
    ],
)
def test_extended_mesh_corpus(tmp_path, name, sha256, count, read, round_trip):
    directory = os.environ.get("STL2OBJ_MESH_CORPUS")
    if not directory:
        pytest.skip("set STL2OBJ_MESH_CORPUS to the downloaded mesh directory")

    source = Path(directory) / name
    assert hashlib.sha256(source.read_bytes()).hexdigest() == sha256
    expected = read(source)
    assert len(expected) == count
    round_trip(source, expected, tmp_path)
