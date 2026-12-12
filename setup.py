from setuptools import setup, Extension
from setuptools.command.build_ext import build_ext

import sys
import os
import re
from pathlib import Path

try:
    from Cython.Build import cythonize
except (ImportError, ModuleNotFoundError) as import_cython_error:
    sys.exit(
        "Cython not found. Cython is needed to build the extension modules. "
        "Type: `pip install cython` or `pip install -r requirements.txt`"
    )


def get_version() -> str:
    """Get __version__ from __init__.py file."""

    version_file = os.path.join(
        os.path.dirname(__file__), "stl2obj", "__init__.py"
    )
    version_file_data = open(version_file, "rt", encoding="utf-8").read()
    version_regex = r"(?<=^__version__ = ['\"])[^'\"]+(?=['\"]$)"
    try:
        version = re.findall(version_regex, version_file_data, re.M)[0]
        return version
    except IndexError:
        raise ValueError(f"Unable to find version string in {version_file}.")


__name__ = 'stl2obj'

current_dir = Path(__file__).absolute().parent

with open(os.path.join(current_dir, 'requirements.txt')) as req_f:
    requirements = []
    lines = req_f.readlines()

    for line in lines:
        requirements.append(line.replace('\n', '').strip())

source_dir = Path(__name__) / "src"
source_list = source_dir / "sources.txt"
cpp_sources = [
    (source_dir / source).as_posix()
    for source in (current_dir / source_list).read_text(encoding="utf-8").splitlines()
    if source
]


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


extensions = [
    Extension(name=f'{__name__}',
              sources=[f'{__name__}/{__name__}.pyx', *cpp_sources],
              depends=[source_list.as_posix()],
              language='c++',
              ),
]

setup(name=__name__,
      version=get_version(),
      ext_modules=cythonize(extensions),
      cmdclass={"build_ext": Cxx20BuildExt},
      install_requires=requirements,
      include_package_data=True,
      # Disable zip_safe, because:
      #   - Cython won't find `.pxd` files inside installed .egg, hard to compile libs depending on this one
      #   - dynamic loader may need to have the library unzipped to a temporary directory anyway (at import time)
      zip_safe=False,
      python_requires=">=3.6",
      )
