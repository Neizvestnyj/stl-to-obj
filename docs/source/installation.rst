Installation
============

On CPython 3.10 through 3.14, install the package with pip.

.. code-block:: sh

   python -m pip install stl2obj

This installs the Python API and the ``stl2obj`` command. You can also run the
command as ``python -m stl2obj``.

Source builds require a C++20 toolchain and Python development headers.
Install uv for development, sync the locked environment and run the Python suite.

.. code-block:: sh

   uv sync --locked
   uv run --locked pytest

Build the standalone native CLI with CMake 3.20 or newer. On Windows, run
these commands from a Visual Studio developer shell.

.. code-block:: sh

   cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
   cmake --build build/native --config Release
   ctest --test-dir build/native -C Release --output-on-failure

The standalone executable accepts an input path and an output path. Use the
platform-specific executable path in the build directory.

.. code-block:: sh

   stl2obj input.stl output.obj
