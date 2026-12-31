Processing uploads and batches
==============================

Check uploaded models
---------------------

An OBJ can contain points and lines without any faces. Use :ref:`strict-mode`
to reject those files. This example also limits each upload to 10 MiB,
100,000 triangles and 256 corners per face.

.. code-block:: python

   from stl2obj import (
       ConversionLimits, EmptyMeshError, InvalidMeshError, ResourceLimitError, convert,
   )

   limits = ConversionLimits(
       max_input_bytes=10 * 1024 * 1024,
       max_triangles=100_000,
       max_face_vertices=256,
   )

   try:
       convert("model.obj", "model.stl", strict=True, limits=limits)
   except ResourceLimitError as error:
       print(f"{error.limit} exceeded ({error.observed} > {error.maximum})")
   except EmptyMeshError:
       print("The OBJ has no faces")
   except InvalidMeshError as error:
       print(f"Cannot use this model: {error}")
   except OSError as error:
       print(f"File error: {error}")

Pass the path directly so the converter can check the file size before
loading the mesh. If you already have the data in memory, ``convert_bytes``
accepts the same :ref:`conversion-limits`.

If you only need the model dimensions or triangle count, call
``inspect_mesh("model.obj", strict=True, limits=limits)``. Inspection parses
the whole mesh, so skip this step if you plan to convert every upload.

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
and output in memory too. Conversion limits do not guarantee a ceiling on
peak memory use. Measure it on your largest models before choosing a worker
count.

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
