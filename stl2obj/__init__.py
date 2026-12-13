from collections.abc import Callable
from importlib.metadata import version
from os import PathLike
from typing import Literal

from ._native import Stl2Obj

__all__ = [
    "Stl2Obj",
    "__version__",
    "convert",
    "convert_bytes",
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
) -> None:
    """Convert an STL file to OBJ or an OBJ file to binary STL."""
    Stl2Obj().convert(src, dst, debug, callback, progress_callback)


def stl_mode_converter(
    src: _Path,
    dst: _Path,
    mode: _StlMode = "AUTO",
    callback: _Callback | None = None,
    progress_callback: _Callback | None = None,
) -> None:
    """Convert between ASCII and binary STL, using mode as the input format."""
    Stl2Obj().stl_mode_converter(src, dst, mode, callback, progress_callback)


def convert_bytes(data: bytes | memoryview, src_format: str, dst_format: str) -> bytes:
    """Convert STL bytes to OBJ or OBJ bytes to binary STL."""
    return Stl2Obj().convert_bytes(data, src_format, dst_format)


def transcode_stl_bytes(data: bytes | memoryview, mode: _StlMode = "AUTO") -> bytes:
    """Convert STL bytes to the opposite encoding, using mode as the input format."""
    return Stl2Obj().transcode_stl_bytes(data, mode)
