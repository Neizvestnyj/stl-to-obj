Processing uploads and batches
==============================

Check the result
----------------

An OBJ containing only points or lines produces a valid binary STL with
zero triangles. If your application needs faces, check the triangle count
before accepting the result.

.. code-block:: python

   from pathlib import Path
   from stl2obj import convert_bytes

   def read_model(path):
       stl = convert_bytes(Path(path).read_bytes(), "obj", "stl")
       if int.from_bytes(stl[80:84], "little") == 0:
           raise ValueError("The OBJ has no faces")
       return stl

   try:
       model = read_model("model.obj")
   except OSError as error:
       print(f"Could not read the file: {error}")
   except ValueError as error:
       print(f"Cannot use this model: {error}")

Small gaps and lost metadata
----------------------------

Coordinates use float32. An STL with several ``solid`` blocks becomes
one OBJ object. Vertices from different triangles can share an OBJ index
if they are within 0.0001 model units. A gap of 0.00005 units can disappear.
The converter keeps distinct corners of the same triangle separate.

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
