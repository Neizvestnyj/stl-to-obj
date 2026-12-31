"""Public types for mesh conversion and inspection."""

from dataclasses import dataclass, fields
from typing import Literal


_XYZ = tuple[float, float, float]


@dataclass(frozen=True, slots=True)
class MeshInfo:
    """Triangle geometry and source format reported by mesh inspection."""

    format: Literal["stl", "obj"]
    encoding: Literal["ascii", "binary"] | None
    file_size: int
    triangles: int
    bounds: tuple[_XYZ, _XYZ] | None
    dimensions: _XYZ | None


@dataclass(frozen=True, slots=True)
class ConversionLimits:
    """Inclusive input budgets. None disables a limit and zero permits no items.

    Vertices count OBJ position records or STL corners before welding.
    The face vertex budget applies to each OBJ face independently.
    """

    max_input_bytes: int | None = None
    max_vertices: int | None = None
    max_triangles: int | None = None
    max_face_vertices: int | None = None

    def __post_init__(self) -> None:
        for field in fields(self):
            value = getattr(self, field.name)
            if value is None:
                continue
            if isinstance(value, bool) or not isinstance(value, int):
                raise TypeError(f"{field.name} must be an integer or None")
            if not 0 <= int.__int__(value) < 2**64:
                raise ValueError(f"{field.name} must be between 0 and 2**64 - 1")
