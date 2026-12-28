import pickle
from concurrent.futures import ThreadPoolExecutor
from dataclasses import FrozenInstanceError, replace
from pathlib import Path

import pytest

from stl2obj import (
    ConversionLimits,
    InvalidMeshError,
    ResourceLimitError,
    Stl2Obj,
    Stl2ObjError,
    convert,
    convert_bytes,
    stl_mode_converter,
    transcode_stl_bytes,
)

FIXTURES = Path(__file__).parents[1] / "fixtures"
OBJ = (FIXTURES / "triangle.obj").read_bytes()
ASCII = (FIXTURES / "triangle-ascii.stl").read_bytes()
BINARY = (FIXTURES / "triangle-binary.stl").read_bytes()
NAMES = ("max_input_bytes", "max_vertices", "max_triangles", "max_face_vertices")


def test_quad_budget():
    data = b"v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n"
    ok = ConversionLimits(
        max_input_bytes=len(data), max_vertices=4, max_triangles=2, max_face_vertices=4
    )
    assert len(convert_bytes(data, "obj", "stl", limits=ok)) == 184
    for name in NAMES:
        bound = getattr(ok, name)
        with pytest.raises(ResourceLimitError) as exc:
            convert_bytes(data, "obj", "stl", limits=replace(ok, **{name: bound - 1}))
        assert (exc.value.limit, exc.value.maximum, exc.value.observed) == (
            name,
            bound - 1,
            bound,
        )


@pytest.mark.parametrize("name", NAMES)
def test_limit_values(name):
    for value in (True, False, 1.0, "1"):
        with pytest.raises(TypeError, match=name):
            ConversionLimits(**{name: value})
    for value in (-1, 2**64):
        with pytest.raises(ValueError, match=name):
            ConversionLimits(**{name: value})
    maximum = ConversionLimits(**{name: 2**64 - 1})
    assert convert_bytes(OBJ, "obj", "stl", limits=maximum) == convert_bytes(
        OBJ, "obj", "stl"
    )
    assert not hasattr(maximum, "__dict__")
    with pytest.raises(FrozenInstanceError):
        setattr(maximum, name, 1)


def test_zero_budgets():
    limits = ConversionLimits(0, 0, 0, 0)
    assert len(convert_bytes(b"", "obj", "stl", limits=limits)) == 84
    with pytest.raises(ResourceLimitError, match="max_input_bytes"):
        convert_bytes(b"#", "obj", "stl", limits=limits)
    with pytest.raises(ResourceLimitError, match="max_vertices"):
        convert_bytes(
            b"v 0 0 0", "obj", "stl", limits=replace(limits, max_input_bytes=None)
        )
    with pytest.raises(ResourceLimitError, match="max_face_vertices"):
        convert_bytes(OBJ, "obj", "stl", limits=ConversionLimits(max_face_vertices=0))


def test_byte_count_uses_view_nbytes_and_actual_bytes_size():
    class MisleadingBytes(bytes):
        def __len__(self):
            return 0

        def __buffer__(self, flags):
            return memoryview(b"X" * 1000)

    for data in (memoryview(bytearray(16)).cast("I"), MisleadingBytes(bytes(16))):
        with pytest.raises(ResourceLimitError) as caught:
            transcode_stl_bytes(data, limits=ConversionLimits(max_input_bytes=15))
        assert caught.value.args == ("max_input_bytes", 15, 16)

    view = memoryview(b"".join(bytes((byte, 0)) for byte in OBJ))[::2]
    limits = ConversionLimits(max_input_bytes=len(OBJ))
    expected = convert_bytes(OBJ, "obj", "stl")
    assert convert_bytes(MisleadingBytes(OBJ), "obj", "stl", limits=limits) == expected
    assert convert_bytes(view, "obj", "stl", limits=limits) == expected
    with pytest.raises(ResourceLimitError) as caught:
        convert_bytes(
            view, "obj", "stl", limits=ConversionLimits(max_input_bytes=len(OBJ) - 1)
        )
    assert caught.value.observed == len(OBJ)


@pytest.mark.parametrize("data", [ASCII, BINARY])
def test_stl_counts_unwelded_corners_and_ignores_face_limit(data):
    limits = ConversionLimits(len(data), 3, 1, 0)
    assert transcode_stl_bytes(data, limits=limits) == transcode_stl_bytes(data)
    with pytest.raises(ResourceLimitError) as caught:
        transcode_stl_bytes(data, limits=replace(limits, max_vertices=2))
    assert caught.value.args == ("max_vertices", 2, 3)
    with pytest.raises(ResourceLimitError, match="max_triangles"):
        convert_bytes(data, "stl", "obj", limits=replace(limits, max_triangles=0))

    repeated = (
        data + b"\n" + data
        if data == ASCII
        else data[:80] + b"\2\0\0\0" + data[84:] * 2
    )
    with pytest.raises(ResourceLimitError) as caught:
        convert_bytes(repeated, "stl", "obj", limits=ConversionLimits(max_vertices=5))
    assert caught.value.args == ("max_vertices", 5, 6)


def test_obj_counts_across_faces():
    data = b"v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0\nvn 0 0 1\nf 1 2 3\nf 1 2 3"
    limits = ConversionLimits(max_vertices=3, max_triangles=2, max_face_vertices=3)
    assert len(convert_bytes(data, "obj", "stl", limits=limits)) == 184
    with pytest.raises(ResourceLimitError) as caught:
        convert_bytes(data, "obj", "stl", limits=replace(limits, max_triangles=1))
    assert caught.value.args == ("max_triangles", 1, 2)


@pytest.mark.parametrize(
    "data,src,dst,code",
    [(OBJ, "obj", "stl", -1), (ASCII, "stl", "obj", 1), (BINARY, "stl", "stl", 1)],
)
@pytest.mark.parametrize("name", ["max_input_bytes", "max_vertices", "max_triangles"])
def test_file_and_bytes_failures(tmp_path, data, src, dst, code, name):
    source = tmp_path / f"source.{src}"
    output = tmp_path / f"output.{dst}"
    source.write_bytes(data)
    output.write_bytes(b"original")
    file_op = stl_mode_converter if src == dst else convert
    bytes_op = transcode_stl_bytes if src == dst else convert_bytes
    args = () if src == dst else (src, dst)
    limits = ConversionLimits(**{name: 0})
    with pytest.raises(ResourceLimitError) as file_error:
        file_op(source, output, limits=limits)
    with pytest.raises(ResourceLimitError) as bytes_error:
        bytes_op(data, *args, limits=limits)
    error = file_error.value
    assert isinstance(error, Stl2ObjError)
    assert isinstance(error, ValueError)
    assert not isinstance(error, InvalidMeshError)
    assert str(error) == str(bytes_error.value)
    assert error.args == bytes_error.value.args
    restored = pickle.loads(pickle.dumps(error))
    assert (restored.limit, restored.maximum, restored.observed) == error.args
    assert str(restored) == str(error)
    events = []
    file_op(source, output, callback=events.append, limits=limits)
    assert events == [code]
    assert set(tmp_path.iterdir()) == {source, output}
    assert source.read_bytes() == data
    assert output.read_bytes() == b"original"


@pytest.mark.parametrize(
    "data,src,dst,append_at",
    [
        (OBJ, "obj", "stl", 1),
        (ASCII, "stl", "obj", 1),
        (BINARY, "stl", "obj", 1),
        # At the last read progress update, the reader has already seen EOF.
        (OBJ.rstrip(b"\r\n"), "obj", "stl", 90),
        (ASCII, "stl", "obj", 90),
    ],
)
def test_file_grows_after_initial_check(tmp_path, data, src, dst, append_at):
    source = tmp_path / f"source.{src}"
    output = tmp_path / f"output.{dst}"
    source.write_bytes(data)
    progress = []

    def append_line(step):
        progress.append(step)
        if len(progress) == append_at:
            with source.open("ab") as stream:
                stream.write(b" " * 20000)

    limits = ConversionLimits(max_input_bytes=len(data))
    with pytest.raises(ResourceLimitError, match="max_input_bytes"):
        convert(source, output, limits=limits, progress_callback=append_line)
    assert source.stat().st_size == len(data) + 20000
    assert set(tmp_path.iterdir()) == {source}


def test_invalid_limits_precede_callbacks(tmp_path):
    source = tmp_path / "input.stl"
    source.write_bytes(ASCII)
    events = []
    with pytest.raises(TypeError, match="limits"):
        stl_mode_converter(
            source,
            tmp_path / "out.stl",
            limits={},
            callback=events.append,
            progress_callback=events.append,
        )
    assert not events
    with pytest.raises(TypeError, match="limits"):
        Stl2Obj().convert_bytes(OBJ, "obj", "stl", limits=False)


def test_file_exact_limits_and_callbacks(tmp_path):
    source = tmp_path / "input.stl"
    output = tmp_path / "output.stl"
    source.write_bytes(ASCII)
    progress = []
    completed = []
    limits = ConversionLimits(len(ASCII), 3, 1, 0)
    stl_mode_converter(
        source,
        output,
        callback=completed.append,
        progress_callback=progress.append,
        strict=True,
        limits=limits,
    )
    assert completed == [0]
    assert progress == [1] * 100
    assert output.read_bytes() == transcode_stl_bytes(ASCII)


def test_parallel_limits_are_independent():
    converter = Stl2Obj()

    def run(maximum):
        limits = ConversionLimits(max_vertices=maximum)
        if maximum < 3:
            with pytest.raises(ResourceLimitError) as caught:
                converter.convert_bytes(BINARY, "stl", "obj", limits=limits)
            assert caught.value.maximum == maximum
        else:
            assert converter.convert_bytes(BINARY, "stl", "obj", limits=limits)

    with ThreadPoolExecutor(max_workers=4) as pool:
        list(pool.map(run, [0, 3, 2, 4] * 20))
