"""Static checks for the Python package and native extension signatures."""

from collections.abc import Callable
from pathlib import Path

from stl2obj import (
    ConversionLimits,
    MeshInfo,
    ResourceLimitError,
    Stl2Obj,
    convert,
    convert_bytes,
    inspect_mesh,
    inspect_mesh_bytes,
    stl_mode_converter,
    transcode_stl_bytes,
)


def _check_public_api() -> None:
    src = Path("a.stl")
    limits = ConversionLimits(
        max_input_bytes=1_000_000,
        max_vertices=300,
        max_triangles=100,
        max_face_vertices=4,
    )
    a: bytes = convert_bytes(b"", "obj", "stl")
    _path_info: MeshInfo = inspect_mesh(src, strict=True, limits=limits)
    bytes_info: MeshInfo = inspect_mesh_bytes(memoryview(a), "STL", limits=limits)
    _dimensions: tuple[float, float, float] | None = bytes_info.dimensions
    _transcoded: bytes = transcode_stl_bytes(
        memoryview(a), "BIN", strict=True, limits=limits
    )
    file_converter: Callable[[Path, str], None] = convert
    stl_converter: Callable[[Path, str], None] = stl_mode_converter
    file_converter(src, "b.obj")
    stl_converter(src, "b.stl")

    native = Stl2Obj()
    native_bytes: bytes = native.convert_bytes(memoryview(a), "stl", "obj")
    _native_transcoded: bytes = native.transcode_stl_bytes(
        native_bytes, "ASCII", strict=True, limits=limits
    )
    native_file_converter: Callable[[Path, str], None] = native.convert
    native_stl_converter: Callable[[Path, str], None] = native.stl_mode_converter
    native_file_converter(src, "b.obj")
    native_stl_converter(src, "b.stl")

    stl_mode_converter(src, "b.stl", strict=True, limits=limits)
    native.stl_mode_converter(src, "b.stl", strict=True, limits=limits)
    convert(src, "b.obj", weld_tolerance=None, strict=True, limits=limits)
    native.convert(src, "b.obj", weld_tolerance=0.125, strict=True, limits=limits)
    _exact: bytes = convert_bytes(
        a, "stl", "obj", weld_tolerance=0, strict=True, limits=limits
    )
    _separate: bytes = native.convert_bytes(
        a, "stl", "obj", weld_tolerance=None, strict=True, limits=limits
    )


def _check_limit_error(error: ResourceLimitError) -> tuple[str, int, int]:
    return error.limit, error.maximum, error.observed
