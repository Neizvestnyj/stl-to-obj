"""Static checks for the Python package and native extension signatures."""

from collections.abc import Callable
from pathlib import Path

from stl2obj import (
    Stl2Obj,
    convert,
    convert_bytes,
    stl_mode_converter,
    transcode_stl_bytes,
)


def _check_public_api() -> None:
    src = Path("a.stl")
    a: bytes = convert_bytes(b"", "obj", "stl")
    _transcoded: bytes = transcode_stl_bytes(memoryview(a), "BIN", strict=True)
    file_converter: Callable[[Path, str], None] = convert
    stl_converter: Callable[[Path, str], None] = stl_mode_converter
    file_converter(src, "b.obj")
    stl_converter(src, "b.stl")

    native = Stl2Obj()
    native_bytes: bytes = native.convert_bytes(memoryview(a), "stl", "obj")
    _native_transcoded: bytes = native.transcode_stl_bytes(
        native_bytes, "ASCII", strict=True
    )
    native_file_converter: Callable[[Path, str], None] = native.convert
    native_stl_converter: Callable[[Path, str], None] = native.stl_mode_converter
    native_file_converter(src, "b.obj")
    native_stl_converter(src, "b.stl")

    stl_mode_converter(src, "b.stl", strict=True)
    native.stl_mode_converter(src, "b.stl", strict=True)
    convert(src, "b.obj", weld_tolerance=None, strict=True)
    native.convert(src, "b.obj", weld_tolerance=0.125, strict=True)
    _exact: bytes = convert_bytes(a, "stl", "obj", weld_tolerance=0, strict=True)
    _separate: bytes = native.convert_bytes(
        a, "stl", "obj", weld_tolerance=None, strict=True
    )
