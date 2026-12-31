Python API
==========

Files
-----

.. code-block:: python

   from stl2obj import convert, stl_mode_converter

   convert("model.stl", "model.obj")
   convert("model.obj", "roundtrip.stl")
   stl_mode_converter("model.stl", "other.stl")

.. py:function:: convert(src, dst, debug=False, callback=None, progress_callback=None, *, weld_tolerance=1e-4, strict=False, limits=None)

   Convert STL to OBJ or OBJ to binary STL. File extensions are
   case-insensitive. Set ``debug=True`` to print a confirmation on success.

.. py:function:: stl_mode_converter(src, dst, mode="AUTO", callback=None, progress_callback=None, *, strict=False, limits=None)

   Switch between ASCII and binary STL. ``mode`` describes the **input**.
   For example, ``mode="ASCII"`` reads ASCII STL and writes binary STL.
   Use ``"BIN"`` for binary input or leave ``"AUTO"`` to detect it.

Use separate input and output files. Each path can be a string or a
path-like object that returns a string, such as ``pathlib.Path``.
Both functions return ``None`` on success.

In memory
---------

.. py:function:: convert_bytes(data, src_format, dst_format, *, weld_tolerance=1e-4, strict=False, limits=None)

   Convert between ``"stl"`` and ``"obj"``. Format names ignore case and
   omit the leading dot. The reader detects the STL encoding.

.. py:function:: transcode_stl_bytes(data, mode="AUTO", *, strict=False, limits=None)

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

.. _mesh-inspection:

Mesh inspection
---------------

.. py:function:: inspect_mesh(src, *, strict=False, limits=None)

   Read an STL or OBJ file and return a :py:class:`MeshInfo` without
   writing an output file. The file extension determines the format.

.. py:function:: inspect_mesh_bytes(data, format, *, strict=False, limits=None)

   Inspect ``bytes`` or a ``memoryview``. Pass ``"stl"`` or ``"obj"`` as the
   format. Both functions accept upper- and lowercase format names.

.. py:class:: MeshInfo

   This immutable result describes the input and its triangle geometry.

   * ``format`` is ``"stl"`` or ``"obj"``.
   * ``encoding`` is ``"ascii"`` or ``"binary"`` for STL and ``None`` for OBJ.
   * ``file_size`` is the buffer length in bytes or the size of the open file
     in bytes before parsing starts.
   * ``triangles`` counts triangles across all STL solids or after splitting
     OBJ polygons.
   * ``bounds`` is a pair of XYZ tuples giving the minimum and maximum
     coordinates of the triangle corners.
   * ``dimensions`` gives the width, height and depth along X, Y and Z
     in model units.

   Both ``bounds`` and ``dimensions`` are ``None`` for a mesh with no
   triangles. Unused OBJ vertices do not affect either value. Inspection
   measures the input before any :ref:`vertex-welding` during export.

.. _strict-mode:

Strict mode
-----------

Pass ``strict=True`` when converting or inspecting a mesh to reject
meshes with no triangles and triangles with zero area. The converter
checks vertex positions before welding. A zero normal in an STL file
is fine if the vertices form a triangle.

By default, an OBJ with only points or lines produces an empty STL.
The OBJ reader rejects collinear triangle vertices in either mode.
Strict mode does not check whether a mesh is watertight or printable.

.. _conversion-limits:

Conversion limits
-----------------

Pass ``limits=ConversionLimits(...)`` when converting or inspecting a mesh.
Limits apply to one call and work independently of ``strict``.
You can reuse the same immutable settings across calls.

.. py:class:: ConversionLimits(max_input_bytes=None, max_vertices=None, max_triangles=None, max_face_vertices=None)

   * ``max_input_bytes`` counts bytes in the file or buffer. For a
     ``memoryview``, the converter checks ``nbytes`` before copying the data.
   * ``max_vertices`` counts all OBJ ``v`` records, including unused vertices.
     For STL it counts three corners per facet before welding.
   * ``max_triangles`` counts STL facets or the triangles produced by OBJ
     faces. A quadrilateral counts as two triangles.
   * ``max_face_vertices`` limits the number of corners in a single OBJ
     face. It has no effect on STL input.

   Each maximum is inclusive. ``None`` leaves the count unrestricted and
   ``0`` allows none. Integers outside the range ``0`` to ``2**64 - 1`` raise
   ``ValueError``. Booleans and non-integers raise ``TypeError``.

See :doc:`production` for an example of handling oversized uploads.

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

Import these exceptions from ``stl2obj`` for conversion and inspection.

* ``InvalidMeshError`` covers malformed meshes. Its subclasses include
  ``EmptyMeshError`` for a mesh with no triangles in strict mode and
  ``DegenerateFaceError`` for a face with zero area or collapsed edges.
* ``UnsupportedFormatError`` means the input format for inspection or
  the format pair for :py:func:`convert_bytes` is unsupported.
* ``ResourceLimitError`` identifies the exceeded setting in ``limit``.
  ``maximum`` is the configured bound and ``observed`` is the count that
  triggered the error. Conversion can stop before reading the entire mesh.

These errors inherit from ``Stl2ObjError`` and ``ValueError``. File errors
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
