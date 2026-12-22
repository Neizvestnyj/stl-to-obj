from pathlib import Path

import pytest

from stl2obj import Stl2Obj, convert, convert_bytes, stl_mode_converter, transcode_stl_bytes


FIXTURES = Path(__file__).resolve().parents[1] / "fixtures"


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
