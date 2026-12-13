import os
import sys
from pathlib import Path

from Cython.Build import cythonize
from setuptools import Extension, setup
from setuptools.command.build_ext import build_ext


if sys.platform == "darwin":
    os.environ.setdefault("MACOSX_DEPLOYMENT_TARGET", "11.0")


class Cxx20BuildExt(build_ext):
    def build_extensions(self):
        if self.compiler.compiler_type == "msvc":
            flags = ["/std:c++20", "/utf-8"]
        else:
            flags = ["-std=c++20"]
            if sys.platform == "darwin":
                flags.append("-stdlib=libc++")
        for extension in self.extensions:
            extension.extra_compile_args.extend(flags)
        super().build_extensions()


package_dir = Path("stl2obj")
source_dir = package_dir / "src"
source_list = source_dir / "sources.txt"
cpp_sources = [
    (source_dir / source).as_posix()
    for source in source_list.read_text(encoding="utf-8").splitlines()
    if source
]
header_files = [path.as_posix() for path in sorted(source_dir.rglob("*.h"))]

setup(
    ext_modules=cythonize([
        Extension(
            "stl2obj._native",
            sources=[(package_dir / "_native.pyx").as_posix(), *cpp_sources],
            include_dirs=[package_dir.as_posix()],
            depends=[source_list.as_posix(), *header_files],
            language="c++",
        ),
    ], build_dir=str(Path("build", "cython"))),
    cmdclass={"build_ext": Cxx20BuildExt},
)
