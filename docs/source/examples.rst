Examples
========

The command-line Python example takes the source and destination paths.

.. code-block:: sh

   uv run python examples/base_example/main.py input.stl output.obj

For both directions in one Python session, create a converter and pass the
mesh paths in the desired order.

.. code-block:: python

   from pathlib import Path
   from stl2obj import Stl2Obj

   converter = Stl2Obj()
   converter.convert(Path("mesh.stl"), Path("mesh.obj"), callback=print)
   converter.convert(Path("mesh.obj"), Path("result.stl"), callback=print)

The Kivy demo in ``examples/kivy_example`` uses the local python-for-android
recipe and provides a sample STL in its application data directory. Build
instructions are in the repository README.
