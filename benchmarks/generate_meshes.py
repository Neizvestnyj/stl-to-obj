"""Generate deterministic binary STL meshes with two vertex reuse patterns."""

import math
import struct

LAYOUTS = ("grid", "independent")
STL_HEADER_SIZE = 84
STL_FACET = struct.Struct("<12fH")


def binary_stl(count: int, layout: str) -> bytes:
    """Return a binary STL with count counterclockwise triangles in the XY plane."""
    if not 0 < count <= 0xFFFFFFFF:
        raise ValueError("triangle count must fit in a positive STL facet count")
    if layout not in LAYOUTS:
        raise ValueError(f"unknown layout: {layout}")

    grid = layout == "grid"
    cells = (count + 1) // 2 if grid else count
    width = math.isqrt(cells - 1) + 1
    mesh = bytearray(STL_HEADER_SIZE + STL_FACET.size * count)
    mesh[:18] = b"stl2obj benchmarks"
    struct.pack_into("<I", mesh, 80, count)
    offset = STL_HEADER_SIZE
    for cell in range(cells):
        y, x = divmod(cell, width)
        if not grid:
            x *= 2
            y *= 2
        STL_FACET.pack_into(mesh, offset, 0, 0, 1, x, y, 0, x + 1, y, 0, x, y + 1, 0, 0)
        offset += STL_FACET.size
        if grid and offset < len(mesh):
            STL_FACET.pack_into(
                mesh, offset, 0, 0, 1, x + 1, y, 0, x + 1, y + 1, 0, x, y + 1, 0, 0
            )
            offset += STL_FACET.size
    return bytes(mesh)
