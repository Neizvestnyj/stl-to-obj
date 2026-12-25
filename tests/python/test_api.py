import shutil
import struct
import subprocess
import sys
import traceback
from concurrent.futures import ThreadPoolExecutor
from importlib.metadata import version
from pathlib import Path
from threading import Barrier

import pytest

from stl2obj import Stl2Obj, __version__, convert, convert_bytes, stl_mode_converter


FIXTURES = Path(__file__).resolve().parents[1] / "fixtures"
TRIANGLE = [(1.0, 2.0, 4.0), (5.0, 2.0, 4.0), (1.0, 8.0, 4.0)]


def obj_vertices(path):
    return [
        tuple(map(float, line.split()[1:]))
        for line in path.read_text(encoding="utf-8").splitlines()
        if line.startswith("v ")
    ]


def binary_stl_vertices(path):
    data = path.read_bytes()
    assert len(data) == 134
    assert struct.unpack_from("<I", data, 80) == (1,)
    return [struct.unpack_from("<3f", data, offset) for offset in (96, 108, 120)]


def test_version_matches_distribution():
    assert __version__ == version("stl2obj")


def test_mesh_conversion_preserves_coordinates_and_accepts_unicode_paths(tmp_path):
    source = tmp_path / "исходный треугольник.STL"
    obj = tmp_path / "三角形.OBJ"
    stl = tmp_path / "třjúhelník.StL"
    shutil.copyfile(FIXTURES / "triangle-binary.stl", source)

    class CustomPath:
        def __fspath__(self):
            return str(source)

    converter = Stl2Obj()
    assert converter.convert(CustomPath(), obj, debug=False) is None
    assert obj_vertices(obj) == TRIANGLE
    assert converter.convert(str(obj), stl, debug=False) is None
    assert binary_stl_vertices(stl) == TRIANGLE


@pytest.mark.parametrize("wrapped", [False, True])
def test_convert_accepts_str_subclasses_as_paths(wrapped, tmp_path):
    class StringPath(str):
        def __str__(self):
            raise AssertionError("path conversion must use the stored string")

    class WrappedPath:
        def __init__(self, path):
            self.path = path

        def __fspath__(self):
            return self.path

    source = StringPath(FIXTURES / "triangle-ascii.stl")
    destination = tmp_path / "triangle.obj"
    output = StringPath(destination)
    if wrapped:
        source = WrappedPath(source)
        output = WrappedPath(output)

    assert Stl2Obj().convert(source, output, debug=False) is None
    assert obj_vertices(destination) == TRIANGLE


@pytest.mark.parametrize(
    ("mode", "fixture", "output_format"),
    [
        ("ASCII", "triangle-ascii.stl", "binary"),
        ("BIN", "triangle-binary.stl", "ascii"),
        ("AUTO", "triangle-ascii.stl", "binary"),
        ("AUTO", "triangle-binary.stl", "ascii"),
    ],
)
def test_stl_mode_uses_input_format(mode, fixture, output_format, tmp_path):
    destination = tmp_path / "result.STL"
    converter = Stl2Obj()
    assert converter.stl_mode_converter(FIXTURES / fixture, destination, mode) is None
    if output_format == "binary":
        assert binary_stl_vertices(destination) == TRIANGLE
    else:
        assert destination.read_text(encoding="utf-8").startswith("solid ")
        obj = tmp_path / "result.obj"
        converter.convert(destination, obj, debug=False)
        assert obj_vertices(obj) == TRIANGLE


def test_debug_flag_controls_native_logging(tmp_path, capfd):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / "triangle.obj"
    converter = Stl2Obj()
    converter.convert(source, destination, False)
    assert capfd.readouterr() == ("", "")
    converter.convert(source, destination)
    captured = capfd.readouterr()
    assert "Conversion complete" in captured.out
    assert captured.err == ""


def test_module_convert_is_quiet_by_default(tmp_path, capfd):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / "triangle.obj"
    assert convert(source, destination) is None
    assert obj_vertices(destination) == TRIANGLE
    assert capfd.readouterr() == ("", "")

    convert(source, destination, debug=True)
    captured = capfd.readouterr()
    assert "Conversion complete" in captured.out
    assert captured.err == ""


@pytest.mark.parametrize(
    ("method", "source_suffix", "destination_suffix", "code"),
    [
        ("convert", ".stl", ".obj", 1),
        ("convert", ".obj", ".stl", -1),
        ("stl_mode_converter", ".stl", ".stl", 1),
    ],
)
def test_failed_conversion_reports_legacy_code_or_raises(
    method, source_suffix, destination_suffix, code, tmp_path,
):
    source = tmp_path / f"corrupt{source_suffix}"
    destination = tmp_path / f"existing{destination_suffix}"
    source.write_bytes(b"v invalid 0 0\n")
    destination.write_bytes(b"original")
    convert = getattr(Stl2Obj(), method)

    with pytest.raises(ValueError):
        convert(source, destination)
    results = []
    assert convert(source, destination, callback=results.append) is None
    assert results == [code]
    assert destination.read_bytes() == b"original"


@pytest.mark.parametrize(
    ("method", "suffix"),
    [("convert", ".obj"), ("stl_mode_converter", ".stl")],
)
def test_missing_destination_parent_raises_before_callbacks(method, suffix, tmp_path):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / "missing" / f"triangle{suffix}"
    events = []
    convert = getattr(Stl2Obj(), method)

    with pytest.raises(OSError, match="directory does not exist"):
        convert(source, destination, callback=events.append, progress_callback=events.append)
    assert events == []


@pytest.mark.parametrize(
    ("method", "fixture", "suffix", "code"),
    [
        ("convert", "triangle-ascii.stl", ".obj", 1),
        ("convert", "triangle.obj", ".stl", -1),
        ("stl_mode_converter", "triangle-ascii.stl", ".stl", 1),
    ],
)
def test_native_io_error_reports_legacy_code_or_raises(method, fixture, suffix, code, tmp_path):
    source = FIXTURES / fixture
    destination = tmp_path / f"directory{suffix}"
    destination.mkdir()
    convert = getattr(Stl2Obj(), method)

    with pytest.raises(OSError):
        convert(source, destination)
    results = []
    assert convert(source, destination, callback=results.append) is None
    assert results == [code]
    assert destination.is_dir()


def test_invalid_mode_raises_value_error(tmp_path):
    source = FIXTURES / "triangle-ascii.stl"
    converter = Stl2Obj()
    destination = tmp_path / "triangle.stl"
    with pytest.raises(ValueError, match="mode"):
        converter.stl_mode_converter(source, destination, "unsupported")
    assert not destination.exists()


def test_argument_validation_does_not_invoke_native_callbacks(tmp_path):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / "triangle.obj"
    converter = Stl2Obj()
    results = []
    with pytest.raises(FileNotFoundError):
        converter.convert(tmp_path / "missing.stl", destination, callback=results.append)
    with pytest.raises(TypeError):
        converter.convert(source, destination.with_suffix(".stl"), callback=results.append)
    with pytest.raises(TypeError):
        converter.convert(b"triangle.stl", destination)
    with pytest.raises(TypeError, match="callback"):
        converter.convert(source, destination, callback=1)
    with pytest.raises(TypeError, match="progress_callback"):
        converter.convert(source, destination, progress_callback=1)
    with pytest.raises(ValueError, match="NUL"):
        converter.convert(source, str(destination) + "\0")
    with pytest.raises(ValueError, match="NUL"):
        converter.stl_mode_converter(source, destination.with_suffix(".stl"), "AUTO\0")
    with pytest.raises(TypeError, match="mode"):
        converter.stl_mode_converter(source, destination.with_suffix(".stl"), None)
    assert results == []
    assert not destination.exists()


def test_missing_source_precedes_suffix(tmp_path):
    events = []
    with pytest.raises(FileNotFoundError):
        convert(tmp_path / "missing.bad", tmp_path / "out.bad", callback=events.append)
    assert events == []


@pytest.mark.parametrize(
    ("tolerance", "error"),
    [
        (-1, ValueError),
        (float("nan"), ValueError),
        (float("inf"), ValueError),
        (-float("inf"), ValueError),
        (10**400, ValueError),
        (True, TypeError),
        (False, TypeError),
        ("0.125", TypeError),
    ],
)
def test_invalid_weld_tolerance_fails_before_conversion(tolerance, error, tmp_path):
    source = FIXTURES / "triangle-binary.stl"
    destination = tmp_path / "existing.obj"
    destination.write_bytes(b"original")
    events = []
    with pytest.raises(error, match="weld_tolerance"):
        convert(source, destination, False, events.append, events.append, weld_tolerance=tolerance)
    assert events == []
    assert destination.read_bytes() == b"original"
    with pytest.raises(error, match="weld_tolerance"):
        convert_bytes(source.read_bytes(), "stl", "obj", weld_tolerance=tolerance)


@pytest.mark.parametrize("tolerance", [None, 0, 0.125])
def test_obj_to_stl_rejects_weld_settings_before_callbacks(tolerance, tmp_path):
    source = FIXTURES / "triangle.obj"
    destination = tmp_path / "existing.stl"
    destination.write_bytes(b"original")
    events = []
    with pytest.raises(ValueError, match="weld_tolerance"):
        Stl2Obj().convert(source, destination, False, events.append, events.append, weld_tolerance=tolerance)
    assert events == []
    assert destination.read_bytes() == b"original"
    convert(source, destination, weld_tolerance=1e-4)
    assert binary_stl_vertices(destination) == TRIANGLE


@pytest.mark.parametrize("filename", ["triangle.obj:stream", "..obj"])
def test_destination_suffix_follows_pathlib(filename, tmp_path):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / filename
    events = []

    if destination.suffix == ".obj":
        convert(source, destination, callback=events.append)
        assert events == [0]
        assert obj_vertices(destination) == TRIANGLE
    else:
        with pytest.raises(TypeError, match="Expected STL to OBJ or OBJ to STL"):
            convert(source, destination, callback=events.append, progress_callback=events.append)
        assert events == []
        assert list(tmp_path.iterdir()) == []


@pytest.mark.parametrize("ending", ["/", "/."])
def test_destination_trailing_separator_reports_native_failure(ending, tmp_path):
    source = FIXTURES / "triangle-ascii.stl"
    destination = tmp_path / "triangle.obj"
    events = []
    convert(source, str(destination) + ending, callback=events.append)
    assert events == [1]
    assert not destination.exists()


@pytest.mark.parametrize(
    ("convert_mesh", "suffix"),
    [
        (Stl2Obj().convert, ".obj"),
        (Stl2Obj().stl_mode_converter, ".stl"),
        (convert, ".obj"),
        (stl_mode_converter, ".stl"),
    ],
    ids=["class-convert", "class-stl-mode", "module-convert", "module-stl-mode"],
)
def test_completion_once_after_progress(convert_mesh, suffix, tmp_path):
    events = []
    destination = tmp_path / f"triangle{suffix}"

    def finished(code):
        assert destination.is_file()
        events.append(("finished", code))
        return "ignored"

    def progress(increment):
        events.append(("progress", increment))
        return False

    assert convert_mesh(
        FIXTURES / "triangle-ascii.stl",
        destination,
        callback=finished,
        progress_callback=progress,
    ) is None
    assert events == [("progress", 1)] * 100 + [("finished", 0)]


@pytest.mark.parametrize(
    ("source", "suffix", "args", "read_vertices"),
    [
        ("triangle-ascii.stl", ".obj", [], obj_vertices),
        ("triangle.obj", ".stl", [], binary_stl_vertices),
        ("triangle-ascii.stl", ".stl", ["--mode", "ASCII"], binary_stl_vertices),
    ],
)
def test_cli_converts_mesh(source, suffix, args, read_vertices, tmp_path):
    output = tmp_path / f"mesh with spaces{suffix}"
    result = subprocess.run(
        [sys.executable, "-m", "stl2obj", str(FIXTURES / source), str(output), *args],
        capture_output=True,
        text=True,
    )
    assert result.returncode == 0, result.stderr
    assert (result.stdout, result.stderr) == ("", "")
    assert read_vertices(output) == TRIANGLE


@pytest.mark.parametrize(("value", "count"), [("off", 6), ("0", 3), ("0.125", 3)])
def test_cli_weld_tolerance(value, count, tmp_path):
    source = tmp_path / "repeated.stl"
    data = (FIXTURES / "triangle-binary.stl").read_bytes()
    source.write_bytes(data[:80] + struct.pack("<I", 2) + data[84:] * 2)
    destination = tmp_path / "out.obj"
    result = subprocess.run(
        [sys.executable, "-m", "stl2obj", str(source), str(destination), "--weld-tolerance", value],
        capture_output=True,
        text=True,
    )
    assert result.returncode == 0, result.stderr
    assert obj_vertices(destination) == TRIANGLE * (count // 3)


@pytest.mark.parametrize(
    ("args", "status", "message"),
    [
        ([], 1, "stl2obj:"),
        (["--mode", "invalid"], 2, "invalid choice"),
        (["--weld-tolerance", "invalid"], 2, "--weld-tolerance"),
        (["--weld-tolerance", "-1"], 2, "--weld-tolerance"),
        (["--weld-tolerance", "nan"], 2, "--weld-tolerance"),
        (["--weld-tolerance", "inf"], 2, "--weld-tolerance"),
        (["--weld-tolerance", "off"], 2, "--weld-tolerance"),
        (["--weld-tolerance", "1e-4", "--mode", "AUTO"], 2, "--weld-tolerance"),
    ],
)
def test_cli_reports_errors_on_stderr(args, status, message, tmp_path):
    source = tmp_path / "corrupt.obj"
    source.write_text("v invalid 0 0\n", encoding="utf-8")
    output = tmp_path / "existing.stl"
    output.write_bytes(b"original")
    result = subprocess.run(
        [sys.executable, "-m", "stl2obj", str(source), str(output), *args],
        capture_output=True,
        text=True,
    )
    assert result.returncode == status
    assert result.stdout == ""
    assert message in result.stderr
    assert "Traceback" not in result.stderr
    assert output.read_bytes() == b"original"


def test_progress_failure_preserves_traceback_and_output(tmp_path):
    destination = tmp_path / "existing.obj"
    destination.write_bytes(b"original")
    error = KeyboardInterrupt("abort conversion")
    increments = []
    results = []

    def progress(increment):
        increments.append(increment)
        if sum(increments) == 100:
            raise error

    with pytest.raises(KeyboardInterrupt) as caught:
        Stl2Obj().convert(
            FIXTURES / "triangle-ascii.stl",
            destination,
            debug=False,
            callback=results.append,
            progress_callback=progress,
        )
    assert caught.value is error
    assert traceback.extract_tb(error.__traceback__)[-1].name == "progress"
    assert increments == [1] * 100
    assert results == []
    assert destination.read_bytes() == b"original"
    assert list(tmp_path.iterdir()) == [destination]


def test_completion_failure_propagates_after_publishing(tmp_path):
    destination = tmp_path / "triangle.obj"
    error = RuntimeError("completion failed")
    results = []

    def finished(code):
        results.append(code)
        assert obj_vertices(destination) == TRIANGLE
        raise error

    with pytest.raises(RuntimeError) as caught:
        Stl2Obj().convert(FIXTURES / "triangle-ascii.stl", destination, False, finished)
    assert caught.value is error
    assert traceback.extract_tb(error.__traceback__)[-1].name == "finished"
    assert results == [0]
    assert obj_vertices(destination) == TRIANGLE


def test_parallel_calls_share_no_callback_state(tmp_path):
    converter = Stl2Obj()
    simultaneous = Barrier(2, timeout=10)

    def convert(index):
        increments = []
        results = []
        destination = tmp_path / f"triangle-{index}.obj"

        def progress(increment):
            if not increments:
                simultaneous.wait()
            increments.append(increment)

        converter.convert(
            FIXTURES / "triangle-ascii.stl", destination, False, results.append, progress,
        )
        return increments, results, obj_vertices(destination)

    with ThreadPoolExecutor(max_workers=2) as pool:
        results = list(pool.map(convert, range(2)))
    assert results == [([1] * 100, [0], TRIANGLE)] * 2
