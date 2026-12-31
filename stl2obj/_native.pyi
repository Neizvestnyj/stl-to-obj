from collections.abc import Callable
from os import PathLike
from typing import Literal

from .types import ConversionLimits, MeshInfo

_Path = str | PathLike[str]
_Callback = Callable[[int], object]
_StlMode = Literal["AUTO", "ASCII", "BIN"]

def inspect_mesh(
    src: _Path,
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> MeshInfo: ...
def inspect_mesh_bytes(
    data: bytes | memoryview,
    format: str,
    *,
    strict: bool = False,
    limits: ConversionLimits | None = None,
) -> MeshInfo: ...

class Stl2Obj:
    def convert(
        self,
        src: _Path,
        dst: _Path,
        debug: bool = True,
        callback: _Callback | None = None,
        progress_callback: _Callback | None = None,
        *,
        weld_tolerance: float | None = 1e-4,
        strict: bool = False,
        limits: ConversionLimits | None = None,
    ) -> None: ...
    def stl_mode_converter(
        self,
        src: _Path,
        dst: _Path,
        mode: _StlMode = "AUTO",
        callback: _Callback | None = None,
        progress_callback: _Callback | None = None,
        *,
        strict: bool = False,
        limits: ConversionLimits | None = None,
    ) -> None: ...
    def convert_bytes(
        self,
        data: bytes | memoryview,
        src_format: str,
        dst_format: str,
        *,
        weld_tolerance: float | None = 1e-4,
        strict: bool = False,
        limits: ConversionLimits | None = None,
    ) -> bytes: ...
    def transcode_stl_bytes(
        self,
        data: bytes | memoryview,
        mode: _StlMode = "AUTO",
        *,
        strict: bool = False,
        limits: ConversionLimits | None = None,
    ) -> bytes: ...
