Installation
============

Python package
--------------

.. code-block:: sh

   python -m pip install stl2obj

This installs the Python API and the ``stl2obj`` command. If the command
isn't on your PATH, use ``python -m stl2obj``.

Wheels support CPython 3.10–3.14 on Linux (x86-64 and ARM64), Windows (x64)
and macOS (Intel and Apple Silicon). There are no third-party Python
runtime dependencies.

If pip builds from source, you'll need a C++20 compiler and the development
headers for your Python version. The macOS deployment target defaults to 11.0.

.. _standalone-cli:

Standalone CLI
--------------

To build the converter without Python, install CMake 3.20 or later and
a C++20 compiler. Run these commands from the repository root.
On Windows, use an x64 Visual Studio developer shell.

.. code-block:: sh

   cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
   cmake --build build/native --config Release

With Make or Ninja, run the executable from ``build/native``.

.. code-block:: sh

   build/native/stl2obj model.stl model.obj

Visual Studio puts the executable in a configuration subdirectory.

.. code-block:: powershell

   .\build\native\Release\stl2obj.exe model.stl model.obj

The standalone program takes two paths. Use the :ref:`Python command <python-cli>`
to change the welding tolerance or switch between ASCII and binary STL.
