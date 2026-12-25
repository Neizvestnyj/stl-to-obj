Processing uploads and batches
==============================

Reject empty uploads
--------------------

An OBJ can contain points and lines without any faces. If your application
needs a surface, use :ref:`strict-mode` and catch ``EmptyMeshError`` first.

.. code-block:: python

   from pathlib import Path
   from stl2obj import EmptyMeshError, InvalidMeshError, convert_bytes

   try:
       data = Path("model.obj").read_bytes()
       model = convert_bytes(data, "obj", "stl", strict=True)
   except EmptyMeshError:
       print("The OBJ has no faces")
   except InvalidMeshError as error:
       print(f"Cannot use this model: {error}")
   except OSError as error:
       print(f"Could not read the file: {error}")

Small gaps and lost metadata
----------------------------

An STL with several ``solid`` blocks becomes one OBJ object. A gap of
0.00005 model units can disappear at the default welding tolerance of
0.0001. Use ``weld_tolerance=0`` to preserve gaps that survive float32
rounding. See :ref:`vertex-welding` for the other settings.

When converting back to STL, the order of the triangle's vertices
determines its normal. OBJ materials, texture coordinates, vertex normals
and groups are lost.

Run conversions in parallel
---------------------------

Each conversion holds the mesh in memory, even when you pass file paths.
STL to OBJ also builds a table of vertices. The bytes API keeps the input
and output in memory too. Set upload limits in your application and measure
peak memory on your largest models before choosing a worker count.

Give each job its own destination. Calling ``result()`` on each future
brings conversion errors back to the calling thread.

.. code-block:: python

   from concurrent.futures import ThreadPoolExecutor
   from stl2obj import convert

   with ThreadPoolExecutor(max_workers=2) as pool:
       jobs = [
           pool.submit(convert, "model.stl", "from-stl.obj"),
           pool.submit(convert, "model.obj", "from-obj.stl"),
       ]
       for job in jobs:
           job.result()

A failed conversion leaves the previous output intact. If you use
callbacks, see :ref:`callbacks-and-errors` for when it is safe to open
the file.
