Python API
==========

.. code-block:: python

   from stl2obj import Stl2Obj

   converter = Stl2Obj()
   converter.convert("input.stl", "output.obj", debug=False)
   converter.convert("model.obj", "model.stl")
   converter.stl_mode_converter("input.stl", "other.stl", mode="AUTO")

``convert(src, dst, debug=True, callback=None, progress_callback=None)``
selects STL → OBJ or OBJ → binary STL from the path extensions. Paths accept
strings and path-like objects. Extension matching is case-insensitive.
``debug=False`` suppresses native status output.

``stl_mode_converter(src, dst, mode="AUTO", callback=None, progress_callback=None)``
writes the opposite STL encoding. ``ASCII`` and ``BIN`` explicitly select the
input encoding and ``AUTO`` detects it. Supply separate input and output files.

Callbacks and errors
--------------------

Both methods return ``None`` on success. A completion callback receives ``0``
once the output is committed. A conversion failure reports ``1`` for STL
and ``-1`` for OBJ → STL when a completion callback is supplied. Without a
completion callback, a conversion failure raises an exception. Invalid path
arguments are validated before conversion.

The progress callback receives unit increments on the thread that called the
method. Its exceptions are propagated and leave any existing output intact.
An exception from the completion callback propagates after the conversion
has finished. Use the completion result to determine success.

Geometry and file handling
--------------------------

Coordinates stay in the input coordinate system. STL facet normals are stored
for STL-to-STL conversion. For OBJ-to-STL, each facet normal is computed from
the winding of its triangle. OBJ materials, vertex normals, textures, and
group metadata are omitted from STL. OBJ polygons are triangulated when they
are simple and planar. Malformed or degenerate OBJ faces cause a conversion
error. Source and destination cannot be the same file.
