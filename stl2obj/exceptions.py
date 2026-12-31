"""Public conversion errors."""


class Stl2ObjError(Exception):
    """Base class for mesh and format errors."""


class ResourceLimitError(Stl2ObjError, ValueError):
    """An input or mesh count exceeded its configured maximum."""

    def __init__(
        self, limit: str, maximum: int, observed: int, message: str | None = None
    ) -> None:
        super().__init__(limit, maximum, observed)
        self.limit = limit
        self.maximum = maximum
        self.observed = observed
        self._message = (
            message or f"{limit} exceeded: maximum {maximum}, observed {observed}"
        )

    def __str__(self) -> str:
        return self._message


class InvalidMeshError(Stl2ObjError, ValueError):
    """The input mesh is malformed or fails validation."""


class EmptyMeshError(InvalidMeshError):
    """Strict validation found no triangles."""


class DegenerateFaceError(InvalidMeshError):
    """A face has zero area or collapsed edges."""


class UnsupportedFormatError(Stl2ObjError, ValueError):
    """The requested mesh format or conversion format pair is unsupported."""
