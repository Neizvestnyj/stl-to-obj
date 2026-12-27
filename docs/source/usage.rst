Python API
==========

Files
-----

.. code-block:: python

   from stl2obj import convert, stl_mode_converter

   convert("model.stl", "model.obj")
   convert("model.obj", "roundtrip.stl")
   stl_mode_converter("model.stl", "other.stl")

.. py:function:: convert(src, dst, debug=False, callback=None, progress_callback=None, *, weld_tolerance=1e-4, strict=False)

   Convert STL to OBJ or OBJ to binary STL. File extensions are
   case-insensitive. Set ``debug=True`` to print a confirmation on success.

.. py:function:: stl_mode_converter(src, dst, mode="AUTO", callback=None, progress_callback=None, *, strict=False)

   Switch between ASCII and binary STL. ``mode`` describes the **input**.
   For example, ``mode="ASCII"`` reads ASCII STL and writes binary STL.
   Use ``"BIN"`` for binary input or leave ``"AUTO"`` to detect it.

Use separate input and output files. Each path can be a string or a
path-like object that returns a string, such as ``pathlib.Path``.
Both functions return ``None`` on success.

In memory
---------

.. py:function:: convert_bytes(data, src_format, dst_format, *, weld_tolerance=1e-4, strict=False)

   Convert between ``"stl"`` and ``"obj"``. Format names ignore case and
   omit the leading dot. The reader detects the STL encoding.

.. py:function:: transcode_stl_bytes(data, mode="AUTO", *, strict=False)

   Switch STL encodings using the same input modes as :py:func:`stl_mode_converter`.

Both functions take ``bytes`` or a ``memoryview`` and return ``bytes``.
A memoryview is copied in logical order, including for strided slices.
An invalid STL mode raises ``ValueError``. A wrong argument type raises
``TypeError``.

.. code-block:: python

   from pathlib import Path
   from stl2obj import convert_bytes, transcode_stl_bytes

   obj = Path("model.obj").read_bytes()
   binary = convert_bytes(obj, "obj", "stl")
   text = transcode_stl_bytes(binary, mode="BIN")

All four functions are also methods on ``Stl2Obj``. The method
``Stl2Obj().convert()`` defaults to ``debug=True``. The module-level
function is quiet by default.

.. _strict-mode:

Strict mode
-----------

Pass ``strict=True`` to any of the four functions or methods to reject
meshes with no triangles and triangles with zero area. The converter
checks vertex positions before welding. A zero normal in an STL file
is fine if the vertices form a triangle.

By default, an OBJ with only points or lines produces an empty STL.
The OBJ reader rejects collinear triangle vertices in either mode.
Strict mode does not check whether a mesh is watertight or printable.

.. _vertex-welding:

Vertex welding
--------------

When exporting STL to OBJ, :py:func:`convert` and :py:func:`convert_bytes`
can reuse one OBJ index for several triangle corners. Pass
``weld_tolerance`` by keyword to control which positions can share an index.

* A positive number sets the maximum Euclidean distance in model units.
  The default is ``0.0001``.
* ``0`` merges only identical positions. Coordinates are rounded to float32
  before comparison.
* ``None`` gives every triangle three new indices, even at shared corners.

If several vertices are in range, the converter may choose any of them.
It keeps distinct corners of a triangle separate and skips merges that
would reverse its winding or flatten it.

Negative or nonfinite values raise ``ValueError``. Strings and booleans
raise ``TypeError``. For OBJ to STL, leave the tolerance at its default.

.. _callbacks-and-errors:

Callbacks and errors
--------------------

Import these exceptions from ``stl2obj`` for both file and in-memory conversions.

* ``InvalidMeshError`` covers malformed meshes. Its subclasses include
  ``EmptyMeshError`` for a mesh with no triangles in strict mode and
  ``DegenerateFaceError`` for a face with zero area or collapsed edges.
* ``UnsupportedFormatError`` means :py:func:`convert_bytes` received an
  unsupported format pair.

All four errors inherit from ``Stl2ObjError`` and ``ValueError``. File errors
raise ``OSError``. If you pass a completion callback, the converter reports
the outcome once by calling ``callback(code)`` instead.

========  ==================================
Code      Meaning
========  ==================================
``0``     The output file is in place.
``1``     STL to OBJ or STL to STL failed.
``-1``    OBJ to STL failed.
========  ==================================

Argument checks run before either callback. A missing source raises
``FileNotFoundError`` and a missing destination directory raises ``OSError``,
even with a completion callback. Invalid path arguments can raise
``TypeError`` or ``ValueError``.

``progress_callback(1)`` runs on the calling thread. A successful conversion
calls it 100 times. The last increment comes **before** the destination
is replaced. Wait for the function to return or for ``callback(0)``
before opening the result.

If the progress callback raises, conversion stops, the existing file stays
intact and the completion callback is skipped. If the completion callback
raises after success, the new file is already in place. Both exceptions
propagate to the caller.

.. _python-cli:

Command line
------------

.. code-block:: sh

   stl2obj model.stl model.obj
   stl2obj model.stl exact.obj --weld-tolerance 0
   stl2obj model.stl separate.obj --weld-tolerance off
   stl2obj model.obj model.stl --strict
   python -m stl2obj --mode AUTO model.stl other.stl

Use ``--strict`` for :ref:`strict-mode` in any conversion.
For STL to OBJ, ``--weld-tolerance`` accepts a distance, ``0`` for exact
matches or ``off`` to disable welding. Use ``--mode`` separately for STL
encoding changes. The standalone C++ executable takes only two paths.

The Python command exits quietly with status 0 on success. Errors go to
stderr. Status 1 means conversion failed and 2 means invalid command usage.
