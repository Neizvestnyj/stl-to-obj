import json
import struct
import subprocess
import sys
from types import SimpleNamespace
from unittest.mock import Mock

import pytest

from benchmarks import run
from benchmarks.generate_meshes import binary_stl
from benchmarks.run import measure, peak_rss_bytes
from stl2obj import convert_bytes


@pytest.mark.parametrize(
    ("layout", "count", "vertices"),
    [
        ("grid", 2, 4),
        ("grid", 3, 5),
        ("independent", 2, 6),
        ("independent", 3, 9),
    ],
)
def test_generated_mesh(layout, count, vertices):
    data = binary_stl(count, layout)
    assert len(data) == 84 + 50 * count
    assert struct.unpack_from("<I", data, 80) == (count,)
    assert data == binary_stl(count, layout)
    for offset in range(84, len(data), 50):
        ax, ay, _, bx, by, _, cx, cy, _ = struct.unpack_from("<9f", data, offset + 12)
        assert (bx - ax) * (cy - ay) - (by - ay) * (cx - ax) > 0
    lines = convert_bytes(data, "stl", "obj").splitlines()
    assert sum(line.startswith(b"f ") for line in lines) == count
    assert sum(line.startswith(b"v ") for line in lines) == vertices


@pytest.mark.parametrize(("count", "layout"), [(0, "grid"), (-1, "grid"), (2, "unknown")])
def test_invalid_mesh_parameters(count, layout):
    with pytest.raises(ValueError):
        binary_stl(count, layout)


def test_unsupported_peak_rss():
    assert peak_rss_bytes("unsupported") is None


@pytest.mark.parametrize(("platform", "expected"), [("linux", 5120), ("darwin", 5)])
def test_unix_peak_rss_units(platform, expected, monkeypatch):
    getrusage = Mock(return_value=SimpleNamespace(ru_maxrss=5))
    monkeypatch.setattr(run, "resource", SimpleNamespace(getrusage=getrusage, RUSAGE_SELF=0))
    assert peak_rss_bytes(platform) == expected
    getrusage.assert_called_once_with(0)


def test_unavailable_unix_peak_rss(monkeypatch):
    monkeypatch.setattr(run, "resource", None)
    assert peak_rss_bytes("linux") is None
    getrusage = Mock(side_effect=OSError)
    monkeypatch.setattr(run, "resource", SimpleNamespace(getrusage=getrusage, RUSAGE_SELF=0))
    assert peak_rss_bytes("linux") is None
    getrusage.side_effect = None
    getrusage.return_value = SimpleNamespace(ru_maxrss=0)
    assert peak_rss_bytes("linux") is None


@pytest.mark.parametrize(
    ("operation", "api", "repeats", "message"),
    [
        ("unknown", "bytes", 1, "operation"),
        ("stl-to-obj", "unknown", 1, "API"),
        ("stl-to-obj", "bytes", 0, "repeats"),
    ],
)
def test_invalid_measurement_parameters(tmp_path, operation, api, repeats, message):
    with pytest.raises(ValueError, match=message):
        measure(tmp_path / "mesh.stl", operation, api, repeats)


def test_measure_rejects_truncated_input(tmp_path):
    source = tmp_path / "mesh.stl"
    source.write_bytes(binary_stl(2, "grid")[:-1])
    with pytest.raises(ValueError, match="binary STL"):
        measure(source, "stl-to-obj", "file", 1)


@pytest.mark.parametrize(
    ("peaks", "expected_peak"),
    [((300, None, 100), 300), ((None, None, None), None)],
)
def test_measure_aggregates_timed_repeats(tmp_path, monkeypatch, peaks, expected_peak):
    source = tmp_path / "mesh.stl"
    source.write_bytes(binary_stl(4, "grid"))
    trials = [(100, 1000, 900), (3, peaks[0], 200), (1, peaks[1], 200), (2, peaks[2], 200)]
    execute = Mock(
        side_effect=[
            SimpleNamespace(
                returncode=0,
                stdout=json.dumps(
                    {"elapsed_ns": elapsed, "peak_rss_bytes": peak, "output_bytes": size}
                ),
            )
            for elapsed, peak, size in trials
        ]
    )
    monkeypatch.setattr(run.subprocess, "run", execute)

    result = measure(source, "stl-to-obj", "bytes", 3)

    assert execute.call_count == 4
    assert result["repeats"] == 3
    assert result["elapsed_ns"] == 2
    assert result["triangles_per_second"] == 2_000_000_000
    assert result["peak_rss_bytes"] == expected_peak
    assert result["output_bytes"] == 200


def test_worker_rejects_wrong_control_points(tmp_path, monkeypatch):
    source = tmp_path / "mesh.stl"
    source.write_bytes(binary_stl(1, "grid"))
    controls = json.dumps([1, {0: [0, 0, 0, 1, 0, 0, 0, 1, 0]}])
    wrong_coordinates = b"v 2 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n"
    monkeypatch.setattr(run, "convert_bytes", lambda *_: wrong_coordinates)
    with pytest.raises(ValueError, match="control point coordinates"):
        run._worker(source, tmp_path / "out.obj", "stl-to-obj", "bytes", controls)


def test_cli(tmp_path):
    report_path = tmp_path / "nested" / "report.json"
    subprocess.run(
        [
            sys.executable,
            "-m",
            "benchmarks.run",
            "--triangles", "3",
            "--repeat", "1",
            "--json", str(report_path),
        ],
        check=True,
    )
    report = json.loads(report_path.read_text(encoding="utf-8"))
    assert report["python_version"]
    assert report["package_version"]
    rows = report["results"]
    assert len(rows) == 16
    assert {(row["layout"], row["operation"], row["api"]) for row in rows} == {
        (layout, operation, api)
        for layout in ("grid", "independent")
        for operation in ("stl-to-obj", "obj-to-stl", "bin-to-ascii", "ascii-to-bin")
        for api in ("file", "bytes")
    }
    for row in rows:
        assert row["triangles"] == 3
        assert row["repeats"] == 1
        assert row["elapsed_ns"] > 0
        assert row["triangles_per_second"] > 0
        assert row["input_bytes"] > 0
        assert row["output_bytes"] > 0
        assert row["peak_rss_bytes"] is None or row["peak_rss_bytes"] > 0
