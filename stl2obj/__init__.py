from importlib.metadata import version

from ._native import Stl2Obj

__all__ = ["Stl2Obj", "__version__"]
__version__ = version("stl2obj")
