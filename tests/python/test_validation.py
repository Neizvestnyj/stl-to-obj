import struct

import pytest

from stl2obj import (
    DegenerateFaceError,
    EmptyMeshError,
    InvalidMeshError,
    Stl2Obj,
    Stl2ObjError,
    UnsupportedFormatError,
    convert,
    convert_bytes,
    stl_mode_converter,
    transcode_stl_bytes,
)
from stl2obj.__main__ import main

COLLINEAR = b"v 0 0 0\nv 1 0 0\nv 2 0 0\nf 1 2 3"
EMPTY_ASCII = b"solid test\nendsolid test\n"


def triangle(x, y):
    return struct.pack("<80sI12fH", b"", 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, x, y, 0, 0)


@pytest.mark.parametrize("data", [b"", b"# empty", b"v 0 0 0\nv 1 0 0\nl 1 2\n"])
def test_empty(data):
    assert len(convert_bytes(data, "obj", "stl")) == 84
    with pytest.raises(EmptyMeshError) as caught:
        convert_bytes(data, "obj", "stl", strict=True)
    assert isinstance(caught.value, ValueError)
    assert isinstance(caught.value, InvalidMeshError)
    assert isinstance(caught.value, Stl2ObjError)


@pytest.mark.parametrize("strict", [False, True])
def test_invalid_obj(strict):
    with pytest.raises(DegenerateFaceError, match="OBJ line 4"):
        convert_bytes(COLLINEAR, "obj", "stl", strict=strict)
    with pytest.raises(InvalidMeshError, match="OBJ line 1") as caught:
        convert_bytes(b"f 1 2 3", "obj", "stl", strict=strict)
    assert type(caught.value) is InvalidMeshError


def test_format_errors():
    with pytest.raises(UnsupportedFormatError) as caught:
        convert_bytes(b"", "obj", "obj")
    assert isinstance(caught.value, ValueError)
    assert isinstance(caught.value, Stl2ObjError)
    with pytest.raises(InvalidMeshError):
        transcode_stl_bytes(b"bad")


@pytest.mark.parametrize(
    "data,error",
    [
        (bytes(84), EmptyMeshError),
        (EMPTY_ASCII, EmptyMeshError),
        (triangle(2, 0), DegenerateFaceError),
    ],
)
@pytest.mark.parametrize("output", ["obj", "stl"])
def test_strict_stl(data, error, output):
    operation = transcode_stl_bytes if output == "stl" else convert_bytes
    args = () if output == "stl" else ("stl", "obj")
    assert operation(data, *args)
    with pytest.raises(error):
        operation(data, *args, strict=True)


def test_validation_precedes_welding_and_ignores_stored_normal():
    assert convert_bytes(triangle(0, 1e-6), "stl", "obj", strict=True)


@pytest.mark.parametrize(
    "operation,src,dst,data,error,code",
    [
        (convert, "obj", "stl", b"", EmptyMeshError, -1),
        (convert, "obj", "stl", COLLINEAR, DegenerateFaceError, -1),
        (convert, "stl", "obj", bytes(84), EmptyMeshError, 1),
        (stl_mode_converter, "stl", "stl", triangle(2, 0), DegenerateFaceError, 1),
    ],
)
def test_strict_files(tmp_path, operation, src, dst, data, error, code):
    source = tmp_path / f"source.{src}"
    destination = tmp_path / f"output.{dst}"
    source.write_bytes(data)
    destination.write_bytes(b"original")
    with pytest.raises(error):
        operation(source, destination, strict=True)
    events = []
    operation(source, destination, strict=True, callback=events.append)
    assert events == [code]
    assert set(tmp_path.iterdir()) == {source, destination}
    assert source.read_bytes() == data
    assert destination.read_bytes() == b"original"


def test_strict_requires_bool():
    converter = Stl2Obj()
    with pytest.raises(TypeError, match="strict"):
        converter.transcode_stl_bytes(bytes(84), strict=1)
    with pytest.raises(TypeError, match="strict"):
        converter.convert_bytes(b"", "obj", "stl", strict=None)


def test_strict_success_callbacks(tmp_path):
    source = tmp_path / "input.stl"
    source.write_bytes(triangle(0, 1))
    progress = []
    completed = []
    convert(
        source,
        tmp_path / "out.obj",
        strict=True,
        callback=completed.append,
        progress_callback=progress.append,
    )
    assert sum(progress) == 100
    assert completed == [0]


def test_cli_strict_mode(tmp_path, capsys):
    source = tmp_path / "input.stl"
    source.write_bytes(EMPTY_ASCII)
    destination = tmp_path / "out.stl"
    assert main([str(source), str(destination), "--strict", "--mode", "AUTO"]) == 1
    assert "no triangles" in capsys.readouterr().err.lower()
    assert not destination.exists()


def test_cli_empty(tmp_path, capsys):
    source = tmp_path / "empty.obj"
    source.touch()
    assert main([str(source), str(tmp_path / "out.stl"), "--strict"]) == 1
    assert "no triangles" in capsys.readouterr().err.lower()
