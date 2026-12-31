How the converter works
=======================

Both command-line programs use the same C++20 readers and writers.
The command installed by pip calls the Python API. The standalone
executable calls the C++ core directly.

Where to find the code
----------------------

``stl2obj/_native.pyx``
   Validates Python arguments and prepares native paths, buffers and options.
   It releases the GIL during conversion and inspection and reacquires it
   for Python callbacks.

``stl2obj/src/conversion.cpp``
   Chooses the reader and writer. Files and byte buffers share the same
   conversion options and :ref:`strict-mode` checks. The converter validates
   the mesh before opening a temporary output file.

``stl2obj/src/inspection.cpp``
   Uses the same STL and OBJ readers as conversion. Each triangle updates
   the count and coordinate bounds. The STL reader can discard each facet
   immediately. The OBJ reader keeps vertices so later faces can refer to them.

``stl2obj/src/mesh.h``
   Defines ``MeshDocument`` with a triangle mesh and a display name.

``stl2obj/src/conversion_limits.h``
   Checks :ref:`conversion-limits` as the readers parse the mesh. The text
   readers also count bytes while reading in case a file grows after the
   initial size check.

``stl2obj/src/stl.cpp``
   Checks the binary file size against the facet count. This also handles
   binary files whose header starts with ``solid``. The reader reports the
   encoding and each solid's name before passing its facets to the caller.
   The writer takes a mesh document and an explicit output encoding.

``stl2obj/src/obj.cpp``
   Reads OBJ records, resolves vertex indices and adds line numbers to
   errors. The writer emits vertices and faces in OBJ format.

``stl2obj/src/geometry/triangulation.cpp``
   Checks that a polygon is planar and its edges do not cross, then
   splits it into triangles by clipping ears. See the
   :doc:`L-shaped face example <examples>`.

``stl2obj/src/geometry/welding.cpp``
   Assigns OBJ vertex indices according to the :ref:`welding tolerance <vertex-welding>`.
   Each export builds its own vertex table. A merge that would collapse
   a triangle or reverse its winding leaves the original positions intact.

``stl2obj/src/output.cpp``
   Writes to a temporary file next to the destination and renames it
   after the stream closes successfully.

Adding a C++ source file
------------------------

Both ``setup.py`` and CMake read ``stl2obj/src/sources.txt``. Add the
new source there. If a parser uses it, check ``tests/fuzz/CMakeLists.txt``
too. The fuzz targets compile each codec directly with sanitizer coverage.

See the `build and test instructions <https://github.com/Neizvestnyj/stl-to-obj/blob/master/CONTRIBUTING.md>`_.
