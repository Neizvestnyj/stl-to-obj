from collections.abc import Callable
from importlib.metadata import version
from os import PathLike
from typing import Literal

from ._native import Stl2Obj

__all__ = ["Stl2Obj", "__version__", "convert", "stl_mode_converter"]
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
