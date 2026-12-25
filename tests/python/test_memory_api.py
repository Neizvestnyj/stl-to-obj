import struct
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from threading import Barrier

import pytest

from stl2obj import Stl2Obj, convert, convert_bytes, stl_mode_converter, transcode_stl_bytes


FIXTURES = Path(__file__).resolve().parents[1] / "fixtures"


def layers(gap):
    return struct.pack("<80sI", b"layers", 2) + b"".join(
        struct.pack("<12fH", 0, 0, 1, 0, 0, z, 1, 0, z, 0, 1, z, 0) for z in (0, gap)
    )


@pytest.mark.parametrize(
    ("gap", "tolerance", "count"),
    [
        (5e-5, 1e-4, 3),
        (2e-4, 1e-4, 6),
        (5e-5, 0, 6),
        (0, 0, 3),
        (0, None, 6),
        (2e-4, 3e-4, 3),
        (5e-5, 1e-300, 6),
    ],
)
def test_weld(gap, tolerance, count):
    data = layers(gap)
    obj = convert_bytes(data, "stl", "obj", weld_tolerance=tolerance)
    assert obj == Stl2Obj().convert_bytes(memoryview(data), "STL", "OBJ", weld_tolerance=tolerance)
    assert sum(line.startswith(b"v ") for line in obj.splitlines()) == count
    assert sum(line.startswith(b"f ") for line in obj.splitlines()) == 2


def test_huge_weld_tolerance_can_reuse_a_distant_corner():
    data = bytearray(layers(0))
    # Move only the first corner of the second facet along Z.
    struct.pack_into("<f", data, 84 + 50 + 12 + 8, 1e30)
    obj = convert_bytes(bytes(data), "stl", "obj", weld_tolerance=1e308)
    assert obj.splitlines()[-2:] == [b"f 1 2 3", b"f 1 2 3"]
    assert sum(line.startswith(b"v ") for line in obj.splitlines()) == 3


@pytest.mark.parametrize("tolerance", [None, 0, 3e-4])
def test_weld_file_and_memory_agree(tolerance, tmp_path):
    source = tmp_path / "layers.STL"
    destination = tmp_path / "layers.OBJ"
    data = layers(2e-4)
    source.write_bytes(data)
    expected = convert_bytes(data, "stl", "obj", weld_tolerance=tolerance)
    for converter in (convert, Stl2Obj().convert):
        destination.write_bytes(b"old content")
        converter(source, destination, False, weld_tolerance=tolerance)
        assert destination.read_bytes() == expected


def test_weld_settings_are_local_to_each_call():
    converter = Stl2Obj()
    data = layers(5e-5)
    simultaneous = Barrier(2, timeout=10)

    def vertex_count(tolerance):
        simultaneous.wait()
        obj = converter.convert_bytes(data, "stl", "obj", weld_tolerance=tolerance)
        return sum(line.startswith(b"v ") for line in obj.splitlines())

    with ThreadPoolExecutor(max_workers=2) as pool:
        assert list(pool.map(vertex_count, [0, 1e-4] * 10)) == [6, 3] * 10
    assert converter.convert_bytes(data, "stl", "obj") == convert_bytes(data, "stl", "obj", weld_tolerance=1e-4)


@pytest.mark.parametrize("tolerance", [None, 0, 3e-4])
def test_obj_input_rejects_nondefault_welding(tolerance):
    obj = (FIXTURES / "triangle.obj").read_bytes()
    with pytest.raises(ValueError, match="weld_tolerance"):
        convert_bytes(obj, "obj", "stl", weld_tolerance=tolerance)
    assert convert_bytes(obj, "obj", "stl", weld_tolerance=1e-4) == convert_bytes(obj, "obj", "stl")


@pytest.mark.parametrize(
    ("fixture", "src_format", "dst_format"),
    [
        ("triangle-ascii.stl", "sTl", "Obj"),
        ("triangle-binary.stl", "STL", "OBJ"),
        ("triangle.obj", "obj", "STL"),
    ],
)
def test_convert_bytes_matches_file_conversion(fixture, src_format, dst_format, tmp_path):
    source = FIXTURES / fixture
    destination = tmp_path / f"converted.{dst_format}"
    convert(source, destination)
    expected = destination.read_bytes()

    data = source.read_bytes()
    assert convert_bytes(data, src_format, dst_format) == expected
    assert Stl2Obj().convert_bytes(data, src_format, dst_format) == expected


@pytest.mark.parametrize(
    ("fixture", "mode"),
    [
        ("triangle-ascii.stl", "AUTO"),
        ("triangle-binary.stl", "AUTO"),
        ("triangle-ascii.stl", "ASCII"),
        ("triangle-binary.stl", "BIN"),
    ],
)
def test_transcode_stl_bytes_matches_file_conversion(fixture, mode, tmp_path, capfd):
    source = FIXTURES / fixture
    destination = tmp_path / "transcoded.stl"
    stl_mode_converter(source, destination, mode)
    expected = destination.read_bytes()

    data = source.read_bytes()
    assert transcode_stl_bytes(data, mode) == expected
    assert Stl2Obj().transcode_stl_bytes(data, mode) == expected
    if mode == "AUTO":
        assert transcode_stl_bytes(data) == expected
    assert capfd.readouterr() == ("", "")


def test_convert_writable_strided_memoryview_without_files(tmp_path, monkeypatch):
    data = (FIXTURES / "triangle-binary.stl").read_bytes()
    assert b"\0" in data
    expected_obj = convert_bytes(data, "stl", "obj")
    expected_ascii = transcode_stl_bytes(data)
    backing = bytearray(len(data) * 2)
    backing[::2] = data
    view = memoryview(backing)[::2]

    monkeypatch.chdir(tmp_path)
    unavailable_temp = str(tmp_path / "missing")
    for variable in ("TEMP", "TMP", "TMPDIR"):
        monkeypatch.setenv(variable, unavailable_temp)

    assert convert_bytes(view, "stl", "obj") == expected_obj
    assert transcode_stl_bytes(view) == expected_ascii
    assert view.tobytes() == data
    assert list(tmp_path.iterdir()) == []


@pytest.mark.parametrize("data", [bytearray(b""), "", None])
def test_in_memory_conversions_reject_other_input_types(data):
    with pytest.raises(TypeError, match="bytes or memoryview"):
        convert_bytes(data, "obj", "stl")
    with pytest.raises(TypeError, match="bytes or memoryview"):
        transcode_stl_bytes(data)


@pytest.mark.parametrize(("src_format", "dst_format"), [(".stl", "obj"), ("STL", "stl"), ("obj", "ply")])
def test_convert_bytes_rejects_unsupported_format_pairs(src_format, dst_format):
    with pytest.raises(ValueError, match="Expected STL to OBJ or OBJ to STL"):
        convert_bytes(b"", src_format, dst_format)


def test_in_memory_conversions_validate_format_and_mode_types():
    with pytest.raises(TypeError, match="must be strings"):
        convert_bytes(b"", b"stl", "obj")
    with pytest.raises(TypeError, match="must be a string"):
        transcode_stl_bytes(b"", None)
    with pytest.raises(ValueError, match="AUTO, ASCII, or BIN"):
        transcode_stl_bytes(b"", "ascii")


def test_in_memory_conversions_reject_malformed_meshes():
    truncated_binary = (FIXTURES / "triangle-binary.stl").read_bytes()[:-1]
    with pytest.raises(ValueError, match="coordinate"):
        convert_bytes(b"v invalid 0 0\n", "obj", "stl")
    with pytest.raises(ValueError, match="STL"):
        convert_bytes(truncated_binary, "stl", "obj")
    with pytest.raises(ValueError, match="Binary STL size"):
        transcode_stl_bytes(truncated_binary, "BIN")
