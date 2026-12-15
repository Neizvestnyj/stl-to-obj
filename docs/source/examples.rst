Examples
========

Convert a concave OBJ face
--------------------------

This OBJ describes an L-shaped face. The last line lists the six vertices
in order around its edge.

.. code-block:: python

   from stl2obj import convert_bytes

   obj = b"""v 0 0 0
   v 6 0 0
   v 6 2 0
   v 2 2 0
   v 2 4 0
   v 0 4 0
   f 1 2 3 4 5 6
   """
   stl = convert_bytes(obj, "obj", "stl")
   assert int.from_bytes(stl[80:84], "little") == 4

.. image:: _static/obj-triangulation.png
   :alt: The L-shaped face splits into four triangles. The upper right corner stays empty.

The numbers refer to the OBJ vertices. Each STL triangle stores the
coordinates of its three corners. You can read the triangle count from
the four bytes after the 80-byte binary STL header.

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
