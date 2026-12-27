"""Public conversion errors."""


class Stl2ObjError(Exception):
    """Base class for mesh and format errors."""


class InvalidMeshError(Stl2ObjError, ValueError):
    """The input mesh is malformed or fails validation."""


class EmptyMeshError(InvalidMeshError):
    """Strict validation found no triangles."""


class DegenerateFaceError(InvalidMeshError):
    """A face has zero area or collapsed edges."""


class UnsupportedFormatError(Stl2ObjError, ValueError):
    """The requested byte format pair is unsupported."""
