Python API
==========

Files
-----

.. code-block:: python

   from stl2obj import convert, stl_mode_converter

   convert("model.stl", "model.obj")
   convert("model.obj", "roundtrip.stl")
   stl_mode_converter("model.stl", "other.stl")

.. py:function:: convert(src, dst, debug=False, callback=None, progress_callback=None)

   Convert STL to OBJ or OBJ to binary STL. File extensions are
   case-insensitive. Set ``debug=True`` to print a confirmation on success.

.. py:function:: stl_mode_converter(src, dst, mode="AUTO", callback=None, progress_callback=None)

   Switch between ASCII and binary STL. ``mode`` describes the **input**.
   For example, ``mode="ASCII"`` reads ASCII STL and writes binary STL.
   Use ``"BIN"`` for binary input or leave ``"AUTO"`` to detect it.

Use separate input and output files. Each path can be a string or a
path-like object that returns a string, such as ``pathlib.Path``.
Both functions return ``None`` on success.

In memory
---------

.. py:function:: convert_bytes(data, src_format, dst_format)

   Convert between ``"stl"`` and ``"obj"``. Format names ignore case and
   omit the leading dot. The reader detects the STL encoding.

.. py:function:: transcode_stl_bytes(data, mode="AUTO")

   Switch STL encodings using the same input modes as :py:func:`stl_mode_converter`.

Both functions take ``bytes`` or a ``memoryview`` and return ``bytes``.
A memoryview is copied in logical order, including for strided slices.
An invalid mesh, format pair or mode raises ``ValueError``. A wrong
argument type raises ``TypeError``.

.. code-block:: python

   from pathlib import Path
   from stl2obj import convert_bytes, transcode_stl_bytes

   obj = Path("model.obj").read_bytes()
   binary = convert_bytes(obj, "obj", "stl")
   text = transcode_stl_bytes(binary, mode="BIN")

All four functions are also methods on ``Stl2Obj``. The method
``Stl2Obj().convert()`` defaults to ``debug=True``. The module-level
function is quiet by default.

.. _callbacks-and-errors:

Callbacks and errors
--------------------

By default, file conversions raise ``ValueError`` for malformed input and
``OSError`` for file errors. If you pass ``callback``, the converter
reports the outcome once by calling ``callback(code)`` instead.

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
   python -m stl2obj --mode AUTO model.stl other.stl

The Python command exits quietly with status 0 on success. Errors go to
stderr. Status 1 means conversion failed and 2 means invalid command usage.
Only the Python command supports ``--mode``.
