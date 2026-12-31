from collections.abc import Callable
from importlib.metadata import version
from os import PathLike
from typing import Literal

from ._native import Stl2Obj
from ._native import inspect_mesh as _inspect_mesh
from ._native import inspect_mesh_bytes as _inspect_mesh_bytes
from .exceptions import (
    DegenerateFaceError,
    EmptyMeshError,
    InvalidMeshError,
    ResourceLimitError,
    Stl2ObjError,
    UnsupportedFormatError,
)
from .types import ConversionLimits, MeshInfo

__all__ = [
    "ConversionLimits",
    "DegenerateFaceError",
    "EmptyMeshError",
    "InvalidMeshError",
    "MeshInfo",
    "ResourceLimitError",
    "Stl2ObjError",
    "UnsupportedFormatError",
    "Stl2Obj",
    "__version__",
    "convert",
    "convert_bytes",
    "inspect_mesh",
    "inspect_mesh_bytes",
    "stl_mode_converter",
    "transcode_stl_bytes",
]
__version__ = version("stl2obj")

_Path = str | PathLike[str]
_Callback = Callable[[int], object]
_StlMode = Literal["AUTO", "ASCII", "BIN"]


def convert(
    src: _Path,
    dst: _Path,
    debug: bool = False,
    callback: _Callback | None = None,
    progress_callback: _Callback | None = None,
    *,
    weld_tolerance: float | None = 1e-4,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> None:
    """Convert an STL file to OBJ or an OBJ file to binary STL.

    For OBJ output, weld_tolerance is an absolute distance in model units.
    Use zero for exact float32 positions or None to keep every corner.
    """
    Stl2Obj().convert(
        src,
        dst,
        debug,
        callback,
        progress_callback,
        weld_tolerance=weld_tolerance,
        strict=strict,
        limits=limits,
    )


def stl_mode_converter(
    src: _Path,
    dst: _Path,
    mode: _StlMode = "AUTO",
    callback: _Callback | None = None,
    progress_callback: _Callback | None = None,
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> None:
    """Convert between ASCII and binary STL, using mode as the input format."""
    Stl2Obj().stl_mode_converter(
        src, dst, mode, callback, progress_callback, strict=strict, limits=limits
    )


def convert_bytes(
    data: bytes | memoryview,
    src_format: str,
    dst_format: str,
    *,
    weld_tolerance: float | None = 1e-4,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> bytes:
    """Convert STL bytes to OBJ or OBJ bytes to binary STL.

    For OBJ output, weld_tolerance has the same meaning as in convert.
    """
    return Stl2Obj().convert_bytes(
        data,
        src_format,
        dst_format,
        weld_tolerance=weld_tolerance,
        strict=strict,
        limits=limits,
    )


def transcode_stl_bytes(
    data: bytes | memoryview,
    mode: _StlMode = "AUTO",
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> bytes:
    """Convert STL bytes to the opposite encoding, using mode as the input format."""
    return Stl2Obj().transcode_stl_bytes(data, mode, strict=strict, limits=limits)


def inspect_mesh(
    src: _Path,
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> MeshInfo:
    """Return geometry metadata for an STL or OBJ file."""
    return _inspect_mesh(src, strict=strict, limits=limits)


def inspect_mesh_bytes(
    data: bytes | memoryview,
    format: str,
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> MeshInfo:
    """Return geometry metadata for STL or OBJ bytes."""
    return _inspect_mesh_bytes(data, format, strict=strict, limits=limits)
