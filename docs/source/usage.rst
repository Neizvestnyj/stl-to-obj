Python API
==========

.. code-block:: python

   from stl2obj import convert, stl_mode_converter

   convert("input.stl", "output.obj")
   convert("model.obj", "model.stl")
   stl_mode_converter("input.stl", "other.stl", mode="AUTO")

``convert(src, dst, debug=False, callback=None, progress_callback=None)``
selects STL → OBJ or OBJ → binary STL from the path extensions. Paths accept
strings and path-like objects that return strings. Extension matching is
case-insensitive. Pass ``debug=True`` to print native status output.

``stl_mode_converter(src, dst, mode="AUTO", callback=None, progress_callback=None)``
writes the opposite STL encoding. ``ASCII`` and ``BIN`` explicitly select the
input encoding and ``AUTO`` detects it. Supply separate input and output files.

The original ``Stl2Obj`` class exposes both methods with the same arguments and
callback behavior. Its ``convert()`` method defaults to ``debug=True``.

Callbacks and errors
--------------------

Both functions return ``None`` on success. A completion callback receives ``0``
once the output is committed. A conversion failure reports ``1`` for STL
and ``-1`` for OBJ → STL when a completion callback is supplied. Without a
completion callback, a conversion failure raises an exception. Invalid path
arguments are validated before conversion.

The progress callback receives unit increments on the thread that called the
function. Its exceptions are propagated and leave any existing output intact.
An exception from the completion callback propagates after the conversion
has finished. Use the completion result to determine success.

In-memory conversion
--------------------

.. code-block:: python

   from stl2obj import convert_bytes, transcode_stl_bytes

   obj_data = convert_bytes(stl_data, "stl", "obj")
   binary_stl = convert_bytes(obj_data, "obj", "stl")
   ascii_stl = transcode_stl_bytes(binary_stl, mode="BIN")

``convert_bytes(data, src_format, dst_format)`` converts STL to OBJ or OBJ to
binary STL. Use ``stl`` and ``obj`` as case-insensitive format names without
dots. It detects the STL input encoding automatically.

``transcode_stl_bytes(data, mode="AUTO")`` writes the opposite STL encoding.
``ASCII`` and ``BIN`` select the input encoding and ``AUTO`` detects it.

Both functions accept ``bytes`` or ``memoryview`` and return ``bytes`` without
creating files. A memoryview is copied in its logical order before conversion.
Both methods are also available on ``Stl2Obj``. Unsupported format pairs,
invalid modes, and malformed meshes raise ``ValueError``. Incorrect argument
types raise ``TypeError``.

Geometry and file handling
--------------------------

Coordinates stay in the input coordinate system. STL facet normals are stored
for STL-to-STL conversion. For OBJ-to-STL, each facet normal is computed from
the winding of its triangle. OBJ materials, vertex normals, textures, and
group metadata are omitted from STL. OBJ polygons are triangulated when they
are simple and planar. Malformed or degenerate OBJ faces cause a conversion
error. Source and destination cannot be the same file.

Command line
------------

The Python package installs the ``stl2obj`` command. The same interface is
available through ``python -m stl2obj``.

.. code-block:: sh

   stl2obj input.stl output.obj
   python -m stl2obj model.obj model.stl
   stl2obj --mode ASCII input.stl binary.stl

Without ``--mode``, the path extensions select STL → OBJ or OBJ → binary STL.
Pass ``--mode AUTO``, ``--mode ASCII``, or ``--mode BIN`` for STL-to-STL
conversion. The mode selects the input encoding and the output uses the
opposite encoding. Use ``stl2obj --help`` to see the available arguments.

Successful conversions are quiet and exit with status ``0``. Conversion
errors exit with status ``1`` and invalid command usage exits with status
``2``. Both report errors to stderr.
