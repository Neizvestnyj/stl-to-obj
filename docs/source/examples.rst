Examples
========

Convert a concave OBJ face
--------------------------

This OBJ describes an L-shaped face. The last line lists the six vertices
in order around its edge.

.. code-block:: python

   from stl2obj import ConversionLimits, convert_bytes

   obj = b"""v 0 0 0
   v 6 0 0
   v 6 2 0
   v 2 2 0
   v 2 4 0
   v 0 4 0
   f 1 2 3 4 5 6
   """
   limits = ConversionLimits(max_face_vertices=6, max_triangles=4)
   stl = convert_bytes(obj, "obj", "stl", strict=True, limits=limits)
   assert int.from_bytes(stl[80:84], "little") == 4

.. image:: _static/obj-triangulation.png
   :alt: The L-shaped face splits into four triangles. The upper right corner stays empty.

The numbers refer to the OBJ vertices. Each STL triangle stores the
coordinates of its three corners. You can read the triangle count from
the four bytes after the 80-byte binary STL header. Lower ``max_triangles``
to three and the converter raises ``ResourceLimitError`` before splitting
the face. Remove the ``f`` line and :ref:`strict-mode` raises ``EmptyMeshError``.

Measure a mesh in memory
------------------------

The face uses only the first three vertices. During :ref:`mesh-inspection`,
the fourth vertex has no effect on the bounds.

.. code-block:: python

   from stl2obj import inspect_mesh_bytes

   obj = b"v 1 2 4\nv 5 2 4\nv 1 8 4\nv 100 200 300\nf 1 2 3\n"
   info = inspect_mesh_bytes(obj, "obj")

   assert info.triangles == 1
   assert info.bounds == ((1, 2, 4), (5, 8, 4))
   assert info.dimensions == (4, 6, 0)

Choose which vertices to share
------------------------------

The sample cube has 12 triangles and 8 distinct corners. Run this example
from the repository root to compare two :ref:`vertex welding <vertex-welding>`
settings.

.. code-block:: python

   from pathlib import Path
   from stl2obj import convert_bytes

   cube = Path("files/cube.stl").read_bytes()
   shared = convert_bytes(cube, "stl", "obj", weld_tolerance=0)
   separate = convert_bytes(cube, "stl", "obj", weld_tolerance=None)

   assert sum(line.startswith(b"v ") for line in shared.splitlines()) == 8
   assert sum(line.startswith(b"v ") for line in separate.splitlines()) == 36

Convert a file with a callback
------------------------------

.. code-block:: python

   from pathlib import Path
   from stl2obj import Stl2Obj

   def finished(code):
       if code == 0:
           print("Saved model.obj")
       else:
           print(f"Conversion failed with code {code}")

   converter = Stl2Obj()
   converter.convert(Path("model.stl"), Path("model.obj"),
                     debug=False, callback=finished)

See :ref:`callbacks-and-errors` for the return codes.

To try the example script from the repository root, use the bundled cube.

.. code-block:: sh

   uv run --locked python examples/base_example/main.py files/cube.stl output.obj
