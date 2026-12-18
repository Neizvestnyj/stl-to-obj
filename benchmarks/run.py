"""Run each conversion in a fresh process and save a JSON benchmark report."""

import argparse
import ctypes
from ctypes import wintypes
import io
import json
from pathlib import Path
import platform
import statistics
import struct
import subprocess
import sys
import tempfile
from time import perf_counter_ns
from typing import BinaryIO

from stl2obj import __version__, convert, convert_bytes, stl_mode_converter, transcode_stl_bytes

from .generate_meshes import LAYOUTS, STL_FACET, STL_HEADER_SIZE, binary_stl

if sys.platform == "win32":
    import winreg

try:
    import resource
except ImportError:
    resource = None

OPERATIONS = {
    "stl-to-obj": ("binary", "obj", None),
    "obj-to-stl": ("obj", "binary", None),
    "bin-to-ascii": ("binary", "ascii", "BIN"),
    "ascii-to-bin": ("ascii", "binary", "ASCII"),
}
APIS = ("file", "bytes")
REPO_ROOT = Path(__file__).resolve().parents[1]


class _ProcessMemoryCounters(ctypes.Structure):
    _fields_ = [
        ("cb", wintypes.DWORD),
        ("PageFaultCount", wintypes.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("WorkingSetSize", ctypes.c_size_t),
        ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPagedPoolUsage", ctypes.c_size_t),
        ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
        ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
        ("PagefileUsage", ctypes.c_size_t),
        ("PeakPagefileUsage", ctypes.c_size_t),
    ]


def peak_rss_bytes(platform: str) -> int | None:
    """Return the process memory high-water mark in bytes when available."""
    if platform in ("linux", "darwin"):
        if resource is None:
            return None
        try:
            peak = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
        except OSError:
            return None
        if peak <= 0:
            return None
        return peak * 1024 if platform == "linux" else peak
    if platform == "win32":
        try:
            get_process = ctypes.windll.kernel32.GetCurrentProcess
            get_process.argtypes = []
            get_process.restype = wintypes.HANDLE
            get_memory = ctypes.windll.psapi.GetProcessMemoryInfo
            get_memory.argtypes = [
                wintypes.HANDLE, ctypes.POINTER(_ProcessMemoryCounters), wintypes.DWORD
            ]
            get_memory.restype = wintypes.BOOL
            counters = _ProcessMemoryCounters()
            counters.cb = ctypes.sizeof(counters)
            if get_memory(get_process(), ctypes.byref(counters), counters.cb):
                return counters.PeakWorkingSetSize or None
        except (AttributeError, OSError):
            return None
    return None


def _binary_summary(stream: BinaryIO, size: int, sample: set[int] | None) -> tuple:
    header = stream.read(STL_HEADER_SIZE)
    if len(header) != STL_HEADER_SIZE:
        raise ValueError("truncated binary STL header")
    count = struct.unpack_from("<I", header, 80)[0]
    if not count or size != STL_HEADER_SIZE + count * STL_FACET.size:
        raise ValueError("invalid binary STL facet count or size")
    faces = {}
    for index in sorted(_control_indices(count) if sample is None else sample):
        if index < count:
            stream.seek(STL_HEADER_SIZE + index * STL_FACET.size)
            faces[index] = list(STL_FACET.unpack(stream.read(STL_FACET.size))[3:12])
    return count, faces


def _control_indices(count: int) -> set[int]:
    return {0, count // 2, count - 1}


def _text_summary(stream: BinaryIO, mesh_format: str, sample: set[int] | None) -> tuple:
    if mesh_format == "obj":
        prefix = b"f "
    else:
        prefix = b"facet "
    if sample is None:
        count = sum(line.lstrip().startswith(prefix) for line in stream)
        sample = _control_indices(count)
        stream.seek(0)

    count = 0
    faces = {}
    if mesh_format == "ascii":
        for line in stream:
            line = line.lstrip()
            if line.startswith(prefix):
                if count in sample:
                    faces[count] = []
                count += 1
            elif count - 1 in faces and line.startswith(b"vertex "):
                faces[count - 1].extend(map(float, line.split()[1:]))
        return count, faces

    for line in stream:
        line = line.lstrip()
        if line.startswith(prefix):
            if count in sample:
                faces[count] = [int(token.split(b"/", 1)[0]) for token in line.split()[1:]]
            count += 1

    # OBJ faces can refer to vertices anywhere in the preceding vertex table.
    wanted = {index for face in faces.values() for index in face}
    vertices = {}
    stream.seek(0)
    index = 0
    for line in stream:
        line = line.lstrip()
        if line.startswith(b"v "):
            index += 1
            if index in wanted:
                vertices[index] = list(map(float, line.split()[1:4]))
                if len(vertices) == len(wanted):
                    break
    return count, {
        face: [coordinate for index in indices for coordinate in vertices[index]]
        for face, indices in faces.items()
    }


def _summary(stream: BinaryIO, size: int, mesh_format: str, sample: set[int] | None = None):
    if mesh_format == "binary":
        return _binary_summary(stream, size, sample)
    return _text_summary(stream, mesh_format, sample)


def _worker(source: Path, destination: Path, operation: str, api: str, controls: str) -> dict:
    source_type, destination_type, mode = OPERATIONS[operation]
    if api == "bytes":
        data = source.read_bytes()
        if mode is None:
            src = "obj" if source_type == "obj" else "stl"
            dst = "obj" if destination_type == "obj" else "stl"
            start = perf_counter_ns()
            output = convert_bytes(data, src, dst)
        else:
            start = perf_counter_ns()
            output = transcode_stl_bytes(data, mode)
    elif mode is None:
        start = perf_counter_ns()
        convert(source, destination)
    else:
        start = perf_counter_ns()
        stl_mode_converter(source, destination, mode)
    elapsed = perf_counter_ns() - start
    peak = peak_rss_bytes(sys.platform)

    expected_count, expected_faces = json.loads(controls)
    expected_faces = {int(index): points for index, points in expected_faces.items()}
    if api == "bytes":
        size = len(output)
        stream = io.BytesIO(output)
    else:
        size = destination.stat().st_size
        stream = destination.open("rb")
    with stream:
        count, faces = _summary(stream, size, destination_type, set(expected_faces))
    if count != expected_count:
        raise ValueError(f"converted output has {count} triangles, expected {expected_count}")
    if faces != expected_faces:
        raise ValueError("converted output changed control point coordinates")
    return {"elapsed_ns": elapsed, "peak_rss_bytes": peak, "output_bytes": size}


def measure(path: Path, operation: str, api: str, repeats: int) -> dict:
    """Validate and measure a prepared benchmark input in fresh processes."""
    if operation not in OPERATIONS:
        raise ValueError(f"unknown operation: {operation}")
    if api not in APIS:
        raise ValueError(f"unknown API: {api}")
    if repeats < 1:
        raise ValueError("repeats must be positive")

    path = path.resolve()
    source_type, destination_type, _ = OPERATIONS[operation]
    input_size = path.stat().st_size
    with path.open("rb") as stream:
        count, faces = _summary(stream, input_size, source_type)
    if count == 0 or any(len(points) != 9 for points in faces.values()):
        raise ValueError("input must contain triangles")

    with tempfile.TemporaryDirectory(prefix="stl2obj-benchmark-") as temp:
        output = Path(temp) / ("output.obj" if destination_type == "obj" else "output.stl")
        command = [
            sys.executable, "-m", "benchmarks.run", "--worker", str(path), str(output),
            operation, api, json.dumps([count, faces]),
        ]
        runs = []
        for index in range(repeats + 1):
            completed = subprocess.run(command, cwd=REPO_ROOT, capture_output=True, text=True)
            if completed.returncode:
                trial = f"repeat {index}" if index else "warmup"
                raise RuntimeError(f"{operation} {api} {trial} failed:\n{completed.stderr.strip()}")
            if index:
                runs.append(json.loads(completed.stdout))
            output.unlink(missing_ok=True)

    elapsed = statistics.median(run["elapsed_ns"] for run in runs)
    output_sizes = {run["output_bytes"] for run in runs}
    if len(output_sizes) != 1:
        raise ValueError("output size varied between repeats")
    return {
        "operation": operation,
        "api": api,
        "triangles": count,
        "repeats": repeats,
        "elapsed_ns": elapsed,
        "triangles_per_second": count * 1_000_000_000 / elapsed,
        "input_bytes": input_size,
        "output_bytes": output_sizes.pop(),
        "peak_rss_bytes": max(
            (run["peak_rss_bytes"] for run in runs if run["peak_rss_bytes"] is not None),
            default=None,
        ),
    }


def _cpu_name() -> str:
    if sys.platform == "win32":
        try:
            with winreg.OpenKey(
                winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DESCRIPTION\System\CentralProcessor\0"
            ) as key:
                return winreg.QueryValueEx(key, "ProcessorNameString")[0].strip()
        except OSError:
            pass
    if sys.platform == "linux":
        try:
            with open("/proc/cpuinfo", encoding="utf-8") as cpuinfo:
                for line in cpuinfo:
                    name, _, value = line.partition(":")
                    if name.strip() == "model name":
                        return value.strip()
        except OSError:
            pass
    return platform.processor() or platform.machine()


def _git_sha() -> str | None:
    try:
        return subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=REPO_ROOT, stderr=subprocess.DEVNULL, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def _positive_number(value: str) -> int:
    number = int(value)
    if number < 1:
        raise argparse.ArgumentTypeError("must be positive")
    return number


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--triangles", nargs="+", type=_positive_number, required=True)
    parser.add_argument("--repeat", type=_positive_number, default=5)
    parser.add_argument("--json", type=Path, required=True, help="write report to this path")
    args = parser.parse_args(argv)

    report = {
        "os": platform.platform(),
        "cpu": _cpu_name(),
        "python_version": platform.python_version(),
        "package_version": __version__,
        "git_sha": _git_sha(),
        "results": [],
    }
    for count in args.triangles:
        for layout in LAYOUTS:
            with tempfile.TemporaryDirectory(prefix="stl2obj-inputs-") as temp:
                inputs = {
                    "binary": Path(temp) / "binary.stl",
                    "ascii": Path(temp) / "ascii.stl",
                    "obj": Path(temp) / "mesh.obj",
                }
                inputs["binary"].write_bytes(binary_stl(count, layout))
                stl_mode_converter(inputs["binary"], inputs["ascii"], "BIN")
                convert(inputs["binary"], inputs["obj"])
                for operation, (source_type, _, _) in OPERATIONS.items():
                    for api in APIS:
                        result = measure(inputs[source_type], operation, api, args.repeat)
                        report["results"].append({"layout": layout, **result})

    args.json.parent.mkdir(parents=True, exist_ok=True)
    args.json.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--worker":
        source, destination, operation, api, controls = sys.argv[2:]
        print(json.dumps(_worker(Path(source), Path(destination), operation, api, controls)))
    else:
        main()
