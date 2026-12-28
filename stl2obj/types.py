"""Options shared by file and in-memory conversions."""

from dataclasses import dataclass, fields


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
